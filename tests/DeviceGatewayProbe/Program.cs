using System.Net;
using System.Net.Http.Headers;
using System.Net.Http.Json;
using System.Net.Security;
using System.Net.Sockets;
using System.Net.WebSockets;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Text;
using System.Text.Json;
using Companion.Application.Simulation;
using Companion.Application.Dialog;
using Companion.Domain.Dialog;
using Companion.Host.Providers;
using Companion.Domain.Behavior;
using Companion.Host.Contracts;
using Companion.Host.Device;
using Companion.Host.Endpoints;
using Microsoft.AspNetCore.Builder;
using Microsoft.AspNetCore.Hosting;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;

var capabilityMode = args is ["--capabilities"];
using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(capabilityMode ? 120 : 45));
var token = deadline.Token;
using var rootKey = ECDsa.Create(ECCurve.NamedCurves.nistP256);
var rootRequest = new CertificateRequest("CN=Companion ephemeral test CA", rootKey, HashAlgorithmName.SHA256);
rootRequest.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, false, 0, true));
rootRequest.CertificateExtensions.Add(new X509KeyUsageExtension(X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign, true));
var utc = DateTimeOffset.UtcNow;
using var root = rootRequest.CreateSelfSigned(utc.AddMinutes(-5), utc.AddHours(1));
using var leafKey = ECDsa.Create(ECCurve.NamedCurves.nistP256);
var leafRequest = new CertificateRequest("CN=Companion ephemeral loopback", leafKey, HashAlgorithmName.SHA256);
var san = new SubjectAlternativeNameBuilder(); san.AddIpAddress(IPAddress.Loopback); san.AddDnsName("koko-gateway.local");
leafRequest.CertificateExtensions.Add(san.Build());
leafRequest.CertificateExtensions.Add(new X509BasicConstraintsExtension(false, false, 0, true));
leafRequest.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(new OidCollection { new("1.3.6.1.5.5.7.3.1") }, false));
using var leafPublic = leafRequest.Create(root, utc.AddMinutes(-4), utc.AddMinutes(50), RandomNumberGenerator.GetBytes(16));
using var leaf = leafPublic.CopyWithPrivateKey(leafKey);
var pfx = leaf.Export(X509ContentType.Pkcs12, "");
using var settings = new GatewaySettings(Guid.NewGuid(), Digest(out var deviceToken), Digest(out var operatorToken),
    X509CertificateLoader.LoadPkcs12(pfx, ""));

// The same production gateway branch and service are exercised on isolated
// ephemeral loopback ports. No OS trust store or firewall changes.
foreach (var valid in new[] { "127.0.0.1", "10.1.2.3", "172.16.0.10", "192.168.1.2" })
    Check(GatewaySettings.ParseDeviceAddress(valid).ToString() == valid, "Private bind");
foreach (var invalid in new[] { "0.0.0.0", "::", "::1", "8.8.8.8", "172.32.0.1", "127.0.0.2", "localhost", "10.1" })
{
    try { GatewaySettings.ParseDeviceAddress(invalid); throw new InvalidOperationException("Accepted unsafe bind"); }
    catch (FormatException) { }
}
Console.WriteLine("PASS explicit private IPv4 validation; no LAN bound in probe");
var devicePort = FreePort(); var operatorPort = FreePort();
while (operatorPort == devicePort) operatorPort = FreePort();
var builder = WebApplication.CreateBuilder(new WebApplicationOptions { EnvironmentName = "Development", Args = [] });
builder.Logging.ClearProviders();
builder.Configuration["AllowedHosts"] = "localhost;127.0.0.1;koko-gateway.local";
builder.WebHost.ConfigureKestrel(options =>
{
    options.Listen(IPAddress.Loopback, operatorPort);
    options.ListenDeviceGateway(devicePort, settings);
});
builder.Services.ConfigureHttpJsonOptions(options => SimulationJson.Configure(options.SerializerOptions));
builder.Services.AddSingleton(TimeProvider.System);
builder.Services.AddSingleton<BehaviorReducer>();
builder.Services.AddSingleton<SimulationService>();
builder.Services.AddSingleton<PersonalityProfile>();
builder.Services.AddSingleton<LanguageRouter>();
builder.Services.AddSingleton<IAiProvider, FakeAiProvider>();
builder.Services.AddSingleton<DialogService>();
builder.Services.AddSingleton(s => new SimulationEventQueue(s.GetRequiredService<SimulationService>(), s.GetRequiredService<TimeProvider>()));
builder.Services.AddSingleton(settings);
builder.Services.AddSingleton<DeviceGateway>();
await using var app = builder.Build();
app.UseDeviceGateway(devicePort, operatorPort);
app.MapSimulationEndpoints();
app.MapDialogEndpoints();
app.MapGet("/health", () => "ok");
await app.StartAsync(token);
try
{
    var secure = $"https://127.0.0.1:{devicePort}";
    var local = $"http://127.0.0.1:{operatorPort}";
    var wire = new Uri($"wss://127.0.0.1:{devicePort}/device/v1/ws");
    using var https = new HttpClient(new HttpClientHandler { UseProxy = false,
        ServerCertificateCustomValidationCallback = (_, certificate, _, errors) => Trust(certificate, errors) });
    using var http = new HttpClient(new HttpClientHandler { UseProxy = false });
    Check((await https.GetAsync(secure + "/health", token)).StatusCode == HttpStatusCode.NotFound, "Gateway health isolation");
    Check((await https.GetAsync(secure + "/api/state", token)).StatusCode == HttpStatusCode.NotFound, "Gateway simulator isolation");
    Check((await http.GetAsync(local + "/api/state", token)).IsSuccessStatusCode, "Existing simulation available locally");
    Check((await http.GetAsync(local + "/device/v1/ws", token)).StatusCode == HttpStatusCode.NotFound, "No device on development listener");
    Check((await http.GetAsync(local + "/device/operator/status", token)).StatusCode == HttpStatusCode.Unauthorized, "Operator requires auth");
    Check((await http.GetAsync(local + "/device/operator/physical-status", token)).StatusCode == HttpStatusCode.Unauthorized, "Physical status requires auth");
    Check((await https.GetAsync(secure + "/device/operator/physical-status", token)).StatusCode == HttpStatusCode.NotFound, "Physical status isolated from LAN");
    using (var wrong = new HttpRequestMessage(HttpMethod.Get, local + "/device/operator/status"))
    {
        wrong.Headers.Authorization = new AuthenticationHeaderValue("Bearer", deviceToken);
        Check((await http.SendAsync(wrong, token)).StatusCode == HttpStatusCode.Unauthorized, "Device not operator");
    }
    http.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", operatorToken);
    if (capabilityMode)
    {
        CapabilityProbe.CheckSettings(settings, leaf);
        await new CapabilityProbe(new($"wss://127.0.0.1:{devicePort}"), new(local), http, () => Client(deviceToken, true),
            () => Client(operatorToken, true), settings.DeviceId, app.Services.GetRequiredService<SimulationService>(), token).RunAsync();
        return;
    }
    Check(await Post("arm") == HttpStatusCode.Conflict, "No arm without session");
    await RejectUpgrade(wire, new string('0',64), true);
    await RejectUpgrade(wire, deviceToken, false);
    Console.WriteLine("PASS real HTTPS route isolation, separate operator/device auth, untrusted certificate");

    Guid first;
    using (var ws = Client(deviceToken, true))
    {
        first = await Connect(ws, wire);
        await RejectUpgrade(wire, deviceToken, true); // no second current session
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=first, seq=2, uptimeMs=100, freeHeap=344656, freePsram=8230096 });
        var echo = await Receive(ws);
        Check(Type(echo) == "gateway.heartbeat" && echo.GetProperty("anchorSeq").GetInt32() == 2, "Heartbeat echo");
        var initial = await Receive(ws);
        Check(Control(initial, false), "Initial disarm");
        await AckControl(ws, first, 3, initial);
        Check(await Post("greet") == HttpStatusCode.Conflict, "Disarmed output blocked");
        Check(await Post("arm", Guid.NewGuid().ToString("D")) == HttpStatusCode.Conflict, "Stale operator session denied");
        Check(await Post("arm", "invalid") == HttpStatusCode.BadRequest, "Malformed operator session denied");
        await Until(async () => await Post("arm", first.ToString("D")) == HttpStatusCode.Accepted, "Session-bound arm");
        var arm = await Receive(ws);
        Check(Control(arm, true), "Explicit arm control");
        await AckControl(ws, first, 4, arm);
        await Until(() => StatusFlag("armed", true), "Arm ACK");
        Check(!(await PhysicalStatus()).GetProperty("expressionsSupported").GetBoolean(), "Legacy session cannot advertise extension");
        foreach (var pose in new[] { "neutral", "happy", "affection", "sad", "angry", "sleepy", "surprised", "curious", "shy", "wink", "skeptical", "thinking" })
            Check(await Post("expression/" + pose, first.ToString("D")) == HttpStatusCode.Conflict, "Legacy rejects all audition commands");
        // Refresh the anchor immediately before the display probe.
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=first, seq=5, uptimeMs=200, freeHeap=344656, freePsram=8230096 });
        echo = await Receive(ws);
        Check(Type(echo) == "gateway.heartbeat" && echo.GetProperty("anchorSeq").GetInt32() == 5, "Fresh anchor");
        Check(await Post("greet", first.ToString("D")) == HttpStatusCode.Accepted, "Session-bound greeting requested");
        var reaction = await Receive(ws);
        var command = reaction.GetProperty("command");
        Check(Type(reaction) == "device.reaction" && reaction.GetProperty("anchorSeq").GetInt32() == 5 &&
            reaction.GetProperty("remainingMs").GetInt32() is > 10 and <= 2000 && command.GetProperty("ttlMs").GetInt32() == 2000 &&
            command.GetProperty("payload").GetProperty("animation").GetString() == "greeting", "Real Application greeting/TTL");
        await Send(ws, new { v=1, type="device.ack", sessionId=first, seq=6, commandId=command.GetProperty("id").GetGuid(),
            correlationId=command.GetProperty("correlationId").GetGuid(), outputGeneration=command.GetProperty("outputGeneration").GetInt64(), result="applied" });
        await Until(async () => (await Status()).GetProperty("lastDisplayAck").GetString() == "applied", "Correlated display ACK");
        var behavior = app.Services.GetRequiredService<SimulationService>();
        var greetedState = behavior.GetState();
        Check((await PhysicalStatus()).GetProperty("lcdReactionsApplied").GetInt64() == 0, "Greeting is not an LCD reaction");
        await Send(ws, new { v=1, type="device.touch", sessionId=first, seq=7, eventId=Guid.NewGuid(), surface="lcd", gesture="tap", uptimeMs=201 });
        await Until(async () => (await Status()).GetProperty("touchCount").GetInt64() == 1, "LCD diagnostic during busy display");
        Check(behavior.GetState() == greetedState, "Busy tap cannot update behavior");
        await Task.Delay(TimeSpan.FromMilliseconds(2100), token);
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=first, seq=8, uptimeMs=2300, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "Fresh post-greeting anchor");
        await Send(ws, new { v=1, type="device.touch", sessionId=first, seq=9, eventId=Guid.NewGuid(), surface="lcd", gesture="tap", uptimeMs=202 });
        await Until(async () => (await Status()).GetProperty("touchCount").GetInt64() == 2, "Stale tap counted");
        Check(behavior.GetState() == greetedState, "Stale tap cannot update behavior");

        var tapId = Guid.NewGuid();
        await Send(ws, new { v=1, type="device.touch", sessionId=first, seq=10, eventId=tapId, surface="lcd", gesture="tap", uptimeMs=2301 });
        var smile = await Receive(ws);
        var tapCommand = smile.GetProperty("command");
        Check(Type(smile) == "device.reaction" && smile.GetProperty("anchorSeq").GetInt32() == 8 &&
            tapCommand.GetProperty("correlationId").GetGuid() == tapId &&
            tapCommand.GetProperty("payload").GetProperty("animation").GetString() == "greeting" &&
            smile.GetProperty("remainingMs").GetInt32() is > 10 and <= 2000, "Fresh LCD reaction via Application");
        Check(behavior.GetState().Mood == greetedState.Mood + 3 && behavior.GetState().Boredom == greetedState.Boredom - 2,
            "LCD-specific behavior semantics");
        Check((await PhysicalStatus()).GetProperty("lcdReactionsApplied").GetInt64() == 0, "Receipt is not applied ACK");
        await Send(ws, new { v=1, type="device.ack", sessionId=first, seq=11, commandId=tapCommand.GetProperty("id").GetGuid(),
            correlationId=Guid.NewGuid(), outputGeneration=tapCommand.GetProperty("outputGeneration").GetInt64(), result="applied" });
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=first, seq=12, uptimeMs=2302, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "ACK ordering barrier");
        Check((await PhysicalStatus()).GetProperty("lcdReactionsApplied").GetInt64() == 0, "Wrong correlation ignored");
        await Send(ws, new { v=1, type="device.ack", sessionId=first, seq=13, commandId=tapCommand.GetProperty("id").GetGuid(),
            correlationId=tapId, outputGeneration=tapCommand.GetProperty("outputGeneration").GetInt64(), result="applied" });
        await Until(async () => (await PhysicalStatus()).GetProperty("lcdReactionsApplied").GetInt64() == 1, "Correlated LCD applied ACK");
        var reactedState = behavior.GetState();
        await Send(ws, new { v=1, type="device.touch", sessionId=first, seq=14, eventId=tapId, surface="lcd", gesture="tap", uptimeMs=2303 });
        await Send(ws, new { v=1, type="device.touch", sessionId=first, seq=15, eventId=Guid.NewGuid(), surface="lcd", gesture="tap", uptimeMs=2304 });
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=first, seq=16, uptimeMs=2305, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "Duplicate and rapid tap ordering barrier");
        Check((await Status()).GetProperty("touchCount").GetInt64() == 4 && behavior.GetState() == reactedState,
            "Duplicate not counted, rapid tap counted but suppressed");
        // Existing Studio Stop goes through the actual SimulationEndpoints.
        using var stop = await http.PostAsJsonAsync(local + "/api/sim/events", new { v=1, id=Guid.NewGuid(), correlationId=Guid.NewGuid(),
            source="simulator", type="control.stop", ts=DateTimeOffset.UtcNow.ToString("O"), payload=new { } }, token);
        Check(stop.IsSuccessStatusCode, "Host Stop");
        var control = await Receive(ws);
        Check(Control(control, false) && control.GetProperty("outputGeneration").GetInt64() > command.GetProperty("outputGeneration").GetInt64(), "Stop invalidates physical generation");
        await AckControl(ws, first, 17, control);
        await Until(() => StatusFlag("armed", false), "Stopped");
        Check(await Post("arm") == HttpStatusCode.Conflict, "Global Stop outranks arm");
        var stoppedState = behavior.GetState();
        await Send(ws, new { v=1, type="device.touch", sessionId=first, seq=18, eventId=Guid.NewGuid(), surface="lcd", gesture="tap", uptimeMs=2306 });
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=first, seq=19, uptimeMs=2307, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "Disarmed tap ordering barrier");
        var physical = await PhysicalStatus();
        Check(physical.GetProperty("status").GetProperty("touchCount").GetInt64() == 5 &&
            physical.GetProperty("lcdReactionsApplied").GetInt64() == 1 && behavior.GetState() == stoppedState,
            "Disarmed tap counted, no reaction");
        Check(!(await Status()).TryGetProperty("lcdReactionsApplied", out _), "Legacy CLI status shape unchanged");
        await ws.CloseAsync(WebSocketCloseStatus.NormalClosure, "test", token);
    }
    await Until(() => StatusFlag("connected", false), "Disconnect");

    // Resume application policy after the existing global Stop test. The next
    // session still starts disarmed; a new explicit operator arm is required.
    var service = app.Services.GetRequiredService<SimulationService>();
    service.Process(new(Guid.NewGuid(), Guid.NewGuid(), DateTimeOffset.UtcNow, PetEventKind.Resume), token);
    Guid extension;
    using (var ws = Client(deviceToken, true))
    {
        extension = await Connect(ws, wire, GatewaySettings.ExpressionWireRevision);
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=extension, seq=2, uptimeMs=100, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "Extension heartbeat");
        var initial = await Receive(ws);
        Check(Control(initial, false), "Extension disarmed on connect");
        await AckControl(ws, extension, 3, initial);
        var status = await PhysicalStatus();
        Check(status.GetProperty("expressionsSupported").GetBoolean() && !status.GetProperty("expressionReady").GetBoolean() &&
            status.GetProperty("lastExpression").ValueKind == JsonValueKind.Null, "Extension capability and fresh state");
        Check(await Post("expression/sad", extension.ToString("D")) == HttpStatusCode.Conflict, "Disarmed audition refused");
        Check(await Post("expression/sad") == HttpStatusCode.BadRequest, "Audition requires session header");
        Check(await Post("expression/Sad", extension.ToString("D")) == HttpStatusCode.NotFound, "Unknown pose refused");
        await Until(async () => await Post("arm", extension.ToString("D")) == HttpStatusCode.Accepted, "Extension arm");
        var arm = await Receive(ws);
        Check(Control(arm, true), "Extension explicit arm");
        await AckControl(ws, extension, 4, arm);
        await Until(async () => (await PhysicalStatus()).GetProperty("expressionReady").GetBoolean(), "Extension ready");
        Check(await Post("expression/sad", first.ToString("D")) == HttpStatusCode.Conflict, "Stale expression session denied");
        var before = service.GetState();
        Check(await Post("expression/sad", extension.ToString("D")) == HttpStatusCode.Accepted, "Explicit audition");
        var frame = await Receive(ws);
        var command = frame.GetProperty("command");
        Check(Type(frame) == "device.expression" && command.GetProperty("type").GetString() == "device.expression" &&
            frame.EnumerateObject().Count() == 7 && command.EnumerateObject().Count() == 8 &&
            command.GetProperty("pose").GetString() == "sad" && command.GetProperty("ttlMs").GetInt32() == 2000 &&
            frame.GetProperty("remainingMs").GetInt32() is > 10 and <= 2000 &&
            frame.GetProperty("anchorSeq").GetInt32() == 2, "Extension exact wire/TTL");
        Check(service.GetState() == before, "Audition does not mutate semantic state");
        Check((await PhysicalStatus()).GetProperty("lastExpression").GetProperty("result").GetString() == "awaitingAck", "Receipt not applied ACK");
        Check(await Post("expression/happy", extension.ToString("D")) == HttpStatusCode.Conflict, "Occupied display refuses audition");
        await Send(ws, new { v=1, type="device.ack", sessionId=extension, seq=5, commandId=command.GetProperty("id").GetGuid(),
            correlationId=Guid.NewGuid(), outputGeneration=command.GetProperty("outputGeneration").GetInt64(), result="applied" });
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=extension, seq=6, uptimeMs=101, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "Expression ACK barrier");
        Check((await PhysicalStatus()).GetProperty("lastExpression").GetProperty("result").GetString() == "awaitingAck", "Mismatched ACK ignored");
        await Send(ws, new { v=1, type="device.ack", sessionId=extension, seq=7, commandId=command.GetProperty("id").GetGuid(),
            correlationId=command.GetProperty("correlationId").GetGuid(), outputGeneration=command.GetProperty("outputGeneration").GetInt64(), result="applied" });
        await Until(async () => (await PhysicalStatus()).GetProperty("lastExpression").GetProperty("result").GetString() == "applied", "Correlated expression ACK");
        Check((await PhysicalStatus()).GetProperty("lcdReactionsApplied").GetInt64() == 0, "Audition not LCD count");
        await Task.Delay(TimeSpan.FromMilliseconds(2100), token);
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=extension, seq=8, uptimeMs=2300, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "Extension fresh anchor");
        await Until(async () => (await PhysicalStatus()).GetProperty("expressionReady").GetBoolean(), "Slot reopens without greeting cooldown");
        Check(await Post("expression/neutral", extension.ToString("D")) == HttpStatusCode.Accepted, "Second pose");
        var secondPose = await Receive(ws);
        var secondCommand = secondPose.GetProperty("command");
        Check(Type(secondPose) == "device.expression" && secondCommand.GetProperty("pose").GetString() == "neutral", "Neutral explicit pose");
        Check(await Post("stop", extension.ToString("D")) == HttpStatusCode.Accepted, "Operator Stop preempts audition");
        var stopped = await Receive(ws);
        Check(Control(stopped, false), "Stop disarms candidate");
        await Send(ws, new { v=1, type="device.ack", sessionId=extension, seq=9, commandId=secondCommand.GetProperty("id").GetGuid(),
            correlationId=secondCommand.GetProperty("correlationId").GetGuid(), outputGeneration=secondCommand.GetProperty("outputGeneration").GetInt64(), result="applied" });
        await AckControl(ws, extension, 10, stopped);
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=extension, seq=11, uptimeMs=2301, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "Stop ACK barrier");
        Check((await PhysicalStatus()).GetProperty("lastExpression").GetProperty("result").GetString() == "canceled" &&
            !(await PhysicalStatus()).GetProperty("expressionReady").GetBoolean(), "Late ACK cannot revive canceled pose");
        Check(await Post("expression/wink", extension.ToString("D")) == HttpStatusCode.Conflict, "Stop blocks another audition");
        await ws.CloseAsync(WebSocketCloseStatus.NormalClosure, "test", token);
    }
    await Until(() => StatusFlag("connected", false), "Extension disconnect");
    Console.WriteLine("PASS exact legacy/extension revision, explicit session-bound expression frames, no semantic mutation, busy, correlation, Stop and late ACK");
    service.Process(new(Guid.NewGuid(), Guid.NewGuid(), DateTimeOffset.UtcNow, PetEventKind.Resume), token);
    using (var ws = Client(deviceToken, true))
    {
        var effects = await Connect(ws, wire, GatewaySettings.EffectsWireRevision);
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=effects, seq=2, uptimeMs=100, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "H213 heartbeat");
        var initial = await Receive(ws);
        Check(Control(initial, false), "H213 initial disarm");
        await AckControl(ws, effects, 3, initial);
        await Until(async () => await Post("arm", effects.ToString("D")) == HttpStatusCode.Accepted, "H213 arm");
        var arm = await Receive(ws);
        await AckControl(ws, effects, 4, arm);
        await Until(async () => (await PhysicalStatus()).GetProperty("expressionReady").GetBoolean(), "H213 ready");
        Check(await Post("expression/sad", effects.ToString("D")) == HttpStatusCode.Accepted, "H213 audition");
        var frame = await Receive(ws);
        var command = frame.GetProperty("command");
        Check(Type(frame) == "device.expression" && command.GetProperty("ttlMs").GetInt32() == 5000 &&
              frame.GetProperty("remainingMs").GetInt32() is > 3010 and <= 5000, "H213 distinct long wire");
        await Send(ws, new { v=1, type="device.ack", sessionId=effects, seq=5, commandId=command.GetProperty("id").GetGuid(),
            correlationId=command.GetProperty("correlationId").GetGuid(), outputGeneration=command.GetProperty("outputGeneration").GetInt64(), result="applied" });
        await Until(async () => (await PhysicalStatus()).GetProperty("lastExpression").GetProperty("result").GetString() == "applied", "H213 ACK");
        await Task.Delay(TimeSpan.FromMilliseconds(2100), token);
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=effects, seq=6, uptimeMs=2300, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "H213 fresh anchor");
        Check(await Post("expression/happy", effects.ToString("D")) == HttpStatusCode.Conflict, "H213 slot still occupied beyond 2 s");
        await Task.Delay(TimeSpan.FromMilliseconds(3100), token);
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=effects, seq=7, uptimeMs=5500, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "H213 second anchor");
        await Until(async () => (await PhysicalStatus()).GetProperty("expressionReady").GetBoolean(), "H213 slot reopens after 5 s");
        Check(await Post("expression/happy", effects.ToString("D")) == HttpStatusCode.Accepted, "H213 next expression");
        Check(Type(await Receive(ws)) == "device.expression", "H213 second expression");
        Check(await Post("stop", effects.ToString("D")) == HttpStatusCode.Accepted, "H213 Stop during long expression");
        var stopped = await Receive(ws);
        Check(Control(stopped, false), "H213 Stop immediate");
        await AckControl(ws, effects, 8, stopped);
        await ws.CloseAsync(WebSocketCloseStatus.NormalClosure, "test", token);
    }
    await Until(() => StatusFlag("connected", false), "H213 disconnect");
    Console.WriteLine("PASS H213 exact negotiated long expression and busy/Stop window");
    using (var ws = Client(deviceToken, true))
    {
        var session = await Connect(ws, wire, GatewaySettings.EffectsWireRevision);
        var id = session.ToString("D");
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=session, seq=2, uptimeMs=100, freeHeap=344656, freePsram=8230096 });
        Check(Type(await Receive(ws)) == "gateway.heartbeat", "Dialogue heartbeat");
        var initial = await Receive(ws);
        await AckControl(ws, session, 3, initial);
        Check(await Post("dialog-on", id) == HttpStatusCode.Conflict, "Dialogue cannot arm");
        await Until(async () => await Post("arm", id) == HttpStatusCode.Accepted, "Dialogue arm");
        await AckControl(ws, session, 4, await Receive(ws));
        await Until(async () => (await PhysicalStatus()).GetProperty("expressionReady").GetBoolean(), "Dialogue ready");
        Check(!(await PhysicalStatus()).GetProperty("dialogExpressions").GetBoolean(), "Arming does not enable dialogue mode");
        Check(await Post("dialog-on", id) == HttpStatusCode.Accepted, "Explicit dialogue mode");
        Check((await PhysicalStatus()).GetProperty("dialogExpressions").GetBoolean(), "Dialogue mode is reported");
        var correlation = Guid.NewGuid();
        var reply = await http.PostAsJsonAsync(local + "/api/chat", new { v=1, correlationId=correlation,
            text="Hello", mode="english", allowHumor=true }, token);
        Check(reply.IsSuccessStatusCode, "Dialogue reply");
        var frame = await Receive(ws);
        var command = frame.GetProperty("command");
        Check(Type(frame) == "device.expression" && command.GetProperty("pose").GetString() == "happy" &&
            command.GetProperty("correlationId").GetGuid() == correlation, "Dialogue expression correlation");
        await Send(ws, new { v=1, type="device.ack", sessionId=session, seq=5, commandId=command.GetProperty("id").GetGuid(),
            correlationId=correlation, outputGeneration=command.GetProperty("outputGeneration").GetInt64(), result="applied" });
        Check(await Post("stop", id) == HttpStatusCode.Accepted, "Dialogue Stop");
        Check(!(await PhysicalStatus()).GetProperty("dialogExpressions").GetBoolean(), "Stop ends dialogue mode");
        var stopped = await Receive(ws);
        Check(Control(stopped, false), "Dialogue Stop preempts output");
        await AckControl(ws, session, 6, stopped);
        await ws.CloseAsync(WebSocketCloseStatus.NormalClosure, "test", token);
    }
    await Until(() => StatusFlag("connected", false), "Dialogue disconnect");
    Console.WriteLine("PASS explicit dialogue mode, fake reply, correlated expression and Stop");
    using (var ws = Client(deviceToken, true))
    {
        var second = await Connect(ws, wire);
        Check(first != second && extension != second, "Fresh session ID");
        await Until(() => StatusFlag("connected", true), "Fresh session registered");
        Check((await PhysicalStatus()).GetProperty("lcdReactionsApplied").GetInt64() == 0, "Fresh session reaction counter");
        Check(!(await PhysicalStatus()).GetProperty("expressionsSupported").GetBoolean() &&
            (await PhysicalStatus()).GetProperty("lastExpression").ValueKind == JsonValueKind.Null, "Legacy reconnect clears extension state");
        Check(await Post("stop", first.ToString("D")) == HttpStatusCode.Conflict, "Old session cannot stop fresh device");
        Check(await Post("greet", first.ToString("D")) == HttpStatusCode.Conflict, "Old session cannot greet fresh device");
        await Send(ws, new { v=1, type="device.heartbeat", sessionId=first, seq=2, uptimeMs=300, freeHeap=1, freePsram=1 });
        await Closed(ws, WebSocketCloseStatus.ProtocolError);
    }
    await Until(() => StatusFlag("connected", false), "Reconnect closed");
    using (var ws = Client(deviceToken, true))
    {
        await ws.ConnectAsync(wire, token);
        await ws.SendAsync(Encoding.UTF8.GetBytes("{\"v\":1,\"v\":1}").AsMemory(), WebSocketMessageType.Text, true, token);
        await Closed(ws, WebSocketCloseStatus.PolicyViolation);
    }
    using (var ws = Client(deviceToken, true))
    {
        // Allow disposal of the previous accepted connection before reconnect.
        await Task.Delay(50, token);
        await ws.ConnectAsync(wire, token);
        await ws.SendAsync(new byte[4097].AsMemory(), WebSocketMessageType.Text, true, token);
        await Closed(ws, WebSocketCloseStatus.MessageTooBig);
    }
    await Task.Delay(50, token);
    using (var ws = Client(deviceToken, true))
    {
        await ws.ConnectAsync(wire, token);
        await Send(ws, new { v=1, type="device.hello", seq=1, deviceId=settings.DeviceId, bootId=Guid.NewGuid(),
            contractHash=new string('a',64), capabilities=new[] { "lcd", "lcdTouch" } });
        await Closed(ws, WebSocketCloseStatus.PolicyViolation);
    }
    Console.WriteLine("PASS real .NET WSS: heartbeat, disarm/arm ACK, Application greeting/LCD reaction, ACK correlation, stale/duplicate/rapid/disarmed tap suppression, Studio Stop, fresh reconnect, malformed/oversize close");

    async Task<HttpStatusCode> Post(string action, string? session = null)
    {
        using var request = new HttpRequestMessage(HttpMethod.Post, local + "/device/operator/" + action);
        if (session is not null) request.Headers.Add("X-Companion-Session", session);
        using var response = await http.SendAsync(request, token);
        return response.StatusCode;
    }
    Task<JsonElement> PhysicalStatus() => Status("physical-status");
    async Task<JsonElement> Status(string route = "status")
    {
        using var response = await http.GetAsync(local + "/device/operator/" + route, token);
        response.EnsureSuccessStatusCode();
        using var document = JsonDocument.Parse(await response.Content.ReadAsByteArrayAsync(token));
        return document.RootElement.Clone();
    }
    async Task<bool> StatusFlag(string name, bool expected) => (await Status()).GetProperty(name).GetBoolean() == expected;
}
finally { await app.StopAsync(CancellationToken.None); }

static byte[] Digest(out string text)
{
    text = Convert.ToHexStringLower(RandomNumberGenerator.GetBytes(32));
    return SHA256.HashData(Encoding.ASCII.GetBytes(text));
}
static int FreePort()
{
    var listener = new TcpListener(IPAddress.Loopback, 0);
    listener.Start(); var port = ((IPEndPoint)listener.LocalEndpoint).Port; listener.Stop(); return port;
}
bool Trust(X509Certificate? certificate, SslPolicyErrors errors)
{
    if (certificate is null || (errors & (SslPolicyErrors.RemoteCertificateNameMismatch | SslPolicyErrors.RemoteCertificateNotAvailable)) != 0) return false;
    using var publicLeaf = X509CertificateLoader.LoadCertificate(certificate.GetRawCertData());
    using var chain = new X509Chain();
    chain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
    chain.ChainPolicy.CustomTrustStore.Add(root);
    chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck; // ephemeral test CA only
    chain.ChainPolicy.DisableCertificateDownloads = true;
    chain.ChainPolicy.ApplicationPolicy.Add(new Oid("1.3.6.1.5.5.7.3.1"));
    return chain.Build(publicLeaf);
}
ClientWebSocket Client(string credential, bool trust)
{
    var ws = new ClientWebSocket();
    ws.Options.Proxy = null;
    ws.Options.SetRequestHeader("Authorization", "Bearer " + credential);
    if (trust) ws.Options.RemoteCertificateValidationCallback = (_, certificate, _, errors) => Trust(certificate, errors);
    return ws;
}
async Task RejectUpgrade(Uri uri, string credential, bool trust)
{
    using var ws = Client(credential, trust);
    try { await ws.ConnectAsync(uri, token); }
    catch (WebSocketException) { return; }
    throw new InvalidOperationException("Unexpected upgrade");
}
async Task<Guid> Connect(ClientWebSocket ws, Uri uri, string revision = GatewaySettings.WireRevision)
{
    await ws.ConnectAsync(uri, token);
    await Send(ws, new { v=1, type="device.hello", seq=1, deviceId=settings.DeviceId, bootId=Guid.NewGuid(),
        contractHash=revision, capabilities=new[] { "lcd", "lcdTouch" } });
    var welcome = await Receive(ws);
    Check(Type(welcome) == "gateway.welcome" && welcome.GetProperty("contractHash").GetString() == revision, "Welcome revision");
    return welcome.GetProperty("sessionId").GetGuid();
}
async Task Send(ClientWebSocket ws, object frame) => await ws.SendAsync(JsonSerializer.SerializeToUtf8Bytes(frame).AsMemory(), WebSocketMessageType.Text, true, token);
async Task<JsonElement> Receive(ClientWebSocket ws)
{
    var buffer = new byte[4096]; var used = 0;
    while (true)
    {
        var result = await ws.ReceiveAsync(buffer.AsMemory(used), token);
        Check(result.MessageType == WebSocketMessageType.Text && used + result.Count <= buffer.Length, "Text frame");
        used += result.Count;
        if (!result.EndOfMessage) { Check(used < buffer.Length, "Frame limit"); continue; }
        using var json = JsonDocument.Parse(buffer.AsMemory(0, used));
        return json.RootElement.Clone();
    }
}
async Task Closed(ClientWebSocket ws, WebSocketCloseStatus expected)
{
    var result = await ws.ReceiveAsync(new byte[4096].AsMemory(), token);
    Check(result.MessageType == WebSocketMessageType.Close && ws.CloseStatus == expected, "Expected protocol close");
    await ws.CloseOutputAsync(WebSocketCloseStatus.NormalClosure, "test", token);
}
async Task AckControl(ClientWebSocket ws, Guid session, int seq, JsonElement frame) => await Send(ws, new { v=1, type="device.ack", seq,
    sessionId=session, controlSeq=frame.GetProperty("seq").GetUInt32(), controlRevision=frame.GetProperty("controlRevision").GetUInt32(),
    outputGeneration=frame.GetProperty("outputGeneration").GetInt64(), result="applied" });
async Task Until(Func<Task<bool>> condition, string name)
{
    for (var attempt=0; attempt<100; attempt++) { if (await condition()) return; await Task.Delay(20, token); }
    throw new InvalidOperationException(name);
}
static string? Type(JsonElement frame) => frame.GetProperty("type").GetString();
static bool Control(JsonElement frame, bool arm) => Type(frame) == "gateway.control" && frame.GetProperty("armed").GetBoolean() == arm && frame.GetProperty("stopped").GetBoolean() != arm;
static void Check(bool condition, string name) { if (!condition) throw new InvalidOperationException(name); }
