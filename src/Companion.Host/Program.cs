using System.Net;
using Companion.Application.Dialog;
using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;
using Companion.Host.Contracts;
using Companion.Host.Endpoints;
using Companion.Host.Providers;
using Companion.Host.Security;
using Companion.Host.Workers;

var builder = WebApplication.CreateBuilder(args);

builder.WebHost.ConfigureKestrel(options =>
{
    options.Listen(IPAddress.Loopback, 5080);
    options.Limits.MaxRequestBodySize = 4096;
});

builder.Services.ConfigureHttpJsonOptions(options => SimulationJson.Configure(options.SerializerOptions));

builder.Services.AddSingleton(TimeProvider.System);
builder.Services.AddSingleton<BehaviorReducer>();
builder.Services.AddSingleton<SimulationService>();
if (builder.Environment.IsDevelopment())
{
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
    builder.Services.AddSingleton<LanguageRouter>();
    var aiProvider = builder.Configuration["Ai:Provider"] ?? "fake";
    switch (aiProvider)
    {
        case "fake":
            builder.Services.AddSingleton<IAiProvider, FakeAiProvider>();
            builder.Services.AddSingleton(DialogDeadline.Default);
            break;
        case "ollama":
            var ollama = builder.Configuration.GetSection("Ai:Ollama").Get<OllamaOptions>() ?? new();
            var baseAddress = ollama.Validate();
            builder.Services.AddSingleton(ollama);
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
            break;
        default:
            throw new InvalidOperationException("Unsupported AI provider.");
    }
    builder.Services.AddSingleton<DialogService>();
}

var app = builder.Build();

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
}

app.Run();
