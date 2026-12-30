using System.Net;
using Companion.Application.Dialog;
using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;
using Companion.Host.Contracts;
using Companion.Host.Context;
using Companion.Host.Endpoints;
using Companion.Host.Device;
using Companion.Host.Providers;
using Companion.Host.Security;
using Companion.Host.Workers;
using Companion.Host.Voice;

var builder = WebApplication.CreateBuilder(args);
builder.Configuration.AddJsonFile("appsettings.Local.json", optional: true);
using var gatewaySettings = GatewaySettings.Load(Environment.GetEnvironmentVariable("COMPANION_DEVICE_GATEWAY_CONFIG"));
if (gatewaySettings is not null)
    builder.Configuration["AllowedHosts"] = "localhost;127.0.0.1;koko-gateway.local";

builder.WebHost.ConfigureKestrel(options =>
{
    options.Listen(IPAddress.Loopback, gatewaySettings?.OperatorPort ?? 5080);
    if (gatewaySettings is not null) options.ListenDeviceGateway(gatewaySettings.DevicePort, gatewaySettings);
    options.Limits.MaxRequestBodySize = 4096;
});

builder.Services.ConfigureHttpJsonOptions(options => SimulationJson.Configure(options.SerializerOptions));

builder.Services.AddSingleton(TimeProvider.System);
builder.Services.AddSingleton<BehaviorReducer>();
builder.Services.AddSingleton<SimulationService>();
if (gatewaySettings is not null)
{
    builder.Services.AddSingleton(gatewaySettings);
    builder.Services.AddSingleton<DeviceGateway>();
}
if (builder.Environment.IsDevelopment())
{
    builder.Services.AddSingleton<LocalPiperVoice>();
    builder.Services.AddSingleton<LocalHolosVoice>();
    builder.Services.AddSingleton<LocalTranscriber>();
    builder.Services.AddHostedService<TranscriberWarmup>();
    builder.Services.AddSingleton<IEncyclopedia, LocalEncyclopedia>();
    builder.Services.AddSingleton<LocalSpeechVoice>();
    builder.Services.AddSingleton(services => new SimulationEventQueue(
        services.GetRequiredService<SimulationService>(), services.GetRequiredService<TimeProvider>()));
    builder.Services.AddHostedService<SimulationEventWorker>();
    var personality = builder.Configuration.GetRequiredSection("Personality").Get<PersonalityProfile>()
        ?? throw new InvalidOperationException("Personality configuration is required.");
    if (!personality.IsValid())
    {
        throw new InvalidOperationException("Personality traits must be 0-100 and the default locale must be supported.");
    }
    builder.Services.AddSingleton(personality);
    builder.Services.AddSingleton(CompanionName.From(builder.Configuration));
    builder.Services.AddSingleton<LanguageRouter>();
    var aiProvider = builder.Configuration["Ai:Provider"] ?? "fake";
    switch (aiProvider)
    {
        case "fake":
            builder.Services.AddSingleton<IAiProvider, FakeAiProvider>();
            builder.Services.AddSingleton(new ModelReadiness(null));
            builder.Services.AddSingleton(DialogDeadline.Default);
            break;
        case "ollama":
            if (!string.IsNullOrEmpty(Environment.GetEnvironmentVariable("COMPANION_CONTEXT_DATA")))
            {
                builder.Services.AddSingleton<LocalContextResolver>();
                builder.Services.AddSingleton<IInputNormalizer>(services => services.GetRequiredService<LocalContextResolver>());
                builder.Services.AddHostedService(services => services.GetRequiredService<LocalContextResolver>());
            }
            var ollama = builder.Configuration.GetSection("Ai:Ollama").Get<OllamaOptions>() ?? new();
            var baseAddress = ollama.Validate();
            builder.Services.AddSingleton(ollama);
            builder.Services.AddSingleton(new ModelReadiness(ollama));
            builder.Services.AddSingleton(new DialogDeadline(TimeSpan.FromSeconds(ollama.TimeoutSeconds)));
            builder.Services.AddHttpClient(OllamaAiProvider.ClientName, client =>
            {
                client.BaseAddress = baseAddress;
                client.Timeout = Timeout.InfiniteTimeSpan;
            }).ConfigurePrimaryHttpMessageHandler(() => new SocketsHttpHandler
            {
                AllowAutoRedirect = false,
                UseProxy = false,
                UseCookies = false
            });
            builder.Services.AddSingleton<IAiProvider, OllamaAiProvider>();
            builder.Services.AddHostedService<ModelWarmup>();
            break;
        default:
            throw new InvalidOperationException("Unsupported AI provider.");
    }
    builder.Services.AddSingleton(services => new LocalMemory(services.GetRequiredService<TimeProvider>(), services.GetRequiredService<ILogger<LocalMemory>>()));
    builder.Services.AddSingleton<ICompanionMemory>(services => services.GetRequiredService<LocalMemory>());
    builder.Services.AddSingleton<DialogService>();
}

var app = builder.Build();

if (gatewaySettings is not null) app.UseDeviceGateway(gatewaySettings.DevicePort, gatewaySettings.OperatorPort);

app.Use(async (context, next) =>
{
    var address = context.Connection.RemoteIpAddress;
    var origin = context.Request.Headers["Origin"].ToString();
    if (!LocalOriginPolicy.Allows(address, origin, app.Environment.IsDevelopment()))
    {
        context.Response.StatusCode = StatusCodes.Status403Forbidden;
        return;
    }

    await next(context);
});

app.MapGet("/health", () => Results.Ok(new { status = "ok", mode = "simulated" }));

if (app.Environment.IsDevelopment())
{
    app.MapSimulationEndpoints();
    app.MapDialogEndpoints();
    app.MapMemoryEndpoints();
    app.MapRemarkEndpoints();
    app.MapTranscriptionEndpoints();
    app.MapGet("/api/voice", (LocalSpeechVoice voice, CompanionName name, HttpContext context) =>
    {
        context.Response.Headers.CacheControl = "no-store";
        return Results.Ok(new { name = name.Name, voices = voice.Voices });
    });
    app.MapGet("/api/ready", async (ModelReadiness model, LocalSpeechVoice voice, TimeProvider clock, HttpContext context) =>
    {
        context.Response.Headers.CacheControl = "no-store";
        // The simulator makes a new certificate every time, so its age says nothing.
        int? days = gatewaySettings is { Simulated: false }
            ? Math.Max(0, (int)Math.Floor((gatewaySettings.Certificate.NotAfter.ToUniversalTime() - clock.GetUtcNow().UtcDateTime).TotalDays)) : null;
        return Results.Ok(new { model = await model.ReadAsync(context.RequestAborted), voices = voice.Locales, pairingDays = days });
    });
    app.MapPost("/api/voice/uk-UA/prepare", async (LocalHolosVoice voice, SimulationService simulation,
        CancellationToken cancellationToken) =>
    {
        if (!simulation.GetDialogPermission().Allowed) return Results.BadRequest();
        return await voice.PrepareAsync(cancellationToken)
            ? Results.NoContent() : Results.StatusCode(StatusCodes.Status503ServiceUnavailable);
    });
    app.MapPost("/api/voice/{locale}", async (string locale, VoiceRequest request, LocalSpeechVoice voice,
        CompanionName name, SimulationService simulation, HttpContext context, CancellationToken cancellationToken) =>
    {
        context.Response.Headers.CacheControl = "no-store";
        var permission = simulation.GetDialogPermission();
        if (!permission.Allowed || !voice.Locales.Contains(locale, StringComparer.Ordinal) ||
            string.IsNullOrWhiteSpace(request.Text) || request.Text.Length > 600)
            return Results.BadRequest();
        var wav = await voice.SynthesizeAsync(locale, name.Speakable(locale, request.Text), cancellationToken);
        return wav is null || simulation.GetDialogPermission() != permission
            ? Results.StatusCode(StatusCodes.Status503ServiceUnavailable)
            : Results.Bytes(wav, "audio/wav");
    });
}

app.Run();

public sealed record VoiceRequest(string? Text);
