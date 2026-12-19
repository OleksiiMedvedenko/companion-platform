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
using Companion.Domain.Behavior;
using Companion.Host.Contracts;
using Companion.Host.Device;
using Companion.Host.Endpoints;
using Microsoft.AspNetCore.Builder;
using Microsoft.AspNetCore.Hosting;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;

using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(45));
var token = deadline.Token;
using var rootKey = ECDsa.Create(ECCurve.NamedCurves.nistP256);
var rootRequest = new CertificateRequest("CN=KoKo ephemeral test CA", rootKey, HashAlgorithmName.SHA256);
rootRequest.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, false, 0, true));
rootRequest.CertificateExtensions.Add(new X509KeyUsageExtension(X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign, true));
var utc = DateTimeOffset.UtcNow;
using var root = rootRequest.CreateSelfSigned(utc.AddMinutes(-5), utc.AddHours(1));
using var leafKey = ECDsa.Create(ECCurve.NamedCurves.nistP256);
var leafRequest = new CertificateRequest("CN=KoKo ephemeral loopback", leafKey, HashAlgorithmName.SHA256);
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
builder.Services.AddSingleton(s => new SimulationEventQueue(s.GetRequiredService<SimulationService>(), s.GetRequiredService<TimeProvider>()));
builder.Services.AddSingleton(settings);
builder.Services.AddSingleton<DeviceGateway>();
await using var app = builder.Build();
app.UseDeviceGateway(devicePort, operatorPort);
app.MapSimulationEndpoints();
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
    using (var wrong = new HttpRequestMessage(HttpMethod.Get, local + "/device/operator/status"))
    {
        wrong.Headers.Authorization = new AuthenticationHeaderValue("Bearer", deviceToken);
        Check((await http.SendAsync(wrong, token)).StatusCode == HttpStatusCode.Unauthorized, "Device not operator");
    }
    http.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", operatorToken);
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
        await Send(ws, new { v=1, type="device.touch", sessionId=first, seq=7, eventId=Guid.NewGuid(), surface="lcd", gesture="tap", uptimeMs=201 });
        await Until(async () => (await Status()).GetProperty("touchCount").GetInt64() == 1, "LCD diagnostic");
        // Existing Studio Stop goes through the actual SimulationEndpoints.
        using var stop = await http.PostAsJsonAsync(local + "/api/sim/events", new { v=1, id=Guid.NewGuid(), correlationId=Guid.NewGuid(),
            source="simulator", type="control.stop", ts=DateTimeOffset.UtcNow.ToString("O"), payload=new { } }, token);
        Check(stop.IsSuccessStatusCode, "Host Stop");
        var control = await Receive(ws);
        Check(Control(control, false) && control.GetProperty("outputGeneration").GetInt64() > command.GetProperty("outputGeneration").GetInt64(), "Stop invalidates physical generation");
        await AckControl(ws, first, 8, control);
        await Until(() => StatusFlag("armed", false), "Stopped");
        Check(await Post("arm") == HttpStatusCode.Conflict, "Global Stop outranks arm");
        await ws.CloseAsync(WebSocketCloseStatus.NormalClosure, "test", token);
    }
    await Until(() => StatusFlag("connected", false), "Disconnect");
    using (var ws = Client(deviceToken, true))
    {
        var second = await Connect(ws, wire);
        Check(first != second, "Fresh session ID");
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
    Console.WriteLine("PASS real .NET WSS: heartbeat, disarm/arm ACK, Application command, LCD telemetry, Studio Stop, fresh reconnect, malformed/oversize close");

    async Task<HttpStatusCode> Post(string action, string? session = null)
    {
        using var request = new HttpRequestMessage(HttpMethod.Post, local + "/device/operator/" + action);
        if (session is not null) request.Headers.Add("X-KoKo-Session", session);
        using var response = await http.SendAsync(request, token);
        return response.StatusCode;
    }
    async Task<JsonElement> Status()
    {
        using var response = await http.GetAsync(local + "/device/operator/status", token);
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
async Task<Guid> Connect(ClientWebSocket ws, Uri uri)
{
    await ws.ConnectAsync(uri, token);
    await Send(ws, new { v=1, type="device.hello", seq=1, deviceId=settings.DeviceId, bootId=Guid.NewGuid(),
        contractHash=GatewaySettings.WireRevision, capabilities=new[] { "lcd", "lcdTouch" } });
    var welcome = await Receive(ws);
    Check(Type(welcome) == "gateway.welcome" && welcome.GetProperty("contractHash").GetString() == GatewaySettings.WireRevision, "Welcome revision");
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
