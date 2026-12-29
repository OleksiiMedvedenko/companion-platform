using System.Net;
using System.Net.Http.Json;
using System.Net.WebSockets;
using System.Security.Cryptography.X509Certificates;
using System.Text.Json;
using System.Text.Json.Nodes;
using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Host.Device;

// Capability revision over the production gateway branch, on ephemeral loopback ports.
internal sealed class CapabilityProbe(Uri wire, Uri local, HttpClient http, Func<ClientWebSocket> client, Func<ClientWebSocket> wrongClient,
    Guid deviceId, SimulationService simulation, CancellationToken token)
{
    private const string Revision = GatewaySettings.CapabilityWireRevision;
    private static readonly string[] All = ["headTouch", "camera", "motion", "idleMotion", "speaker", "microphone"];

    internal static void Check(bool condition, string name) { if (!condition) throw new InvalidOperationException(name); }

    internal static void CheckSettings(GatewaySettings real, X509Certificate2 certificate)
    {
        Check(real is { Simulated: false, OperatorPort: 5080, DevicePort: 5081 }, "Real configuration defaults");
        try
        {
            _ = new GatewaySettings(Guid.NewGuid(), new byte[32], [.. Enumerable.Repeat((byte)1, 32)], certificate, IPAddress.Parse("192.168.1.2"), simulated: true);
            throw new InvalidProgramException("Simulated LAN gateway accepted");
        }
        catch (InvalidOperationException) { }
    }

    internal async Task RunAsync()
    {
        await OlderRevisions();
        Console.WriteLine("PASS older revisions: no capability frame, no media route, capability input rejected");
        await RejectedHellos();
        await HeadTouchAndOrigin();
        Console.WriteLine("PASS grants only from the operator, head touch, arming, session binding, unimplemented capabilities");
        await MediaAndStop();
        Console.WriteLine("PASS media binding, snapshot, Stop during transfer, late chunks, generation change");
        await Uncertainty();
        await MissingEnd();
        Console.WriteLine("PASS lost ACK revoke, revoke timeout close, missing End Stop, reconnect starts disabled");
    }

    private async Task OlderRevisions()
    {
        foreach (var revision in new[] { GatewaySettings.WireRevision, GatewaySettings.ExpressionWireRevision, GatewaySettings.EffectsWireRevision })
        {
            await using var device = await Open(revision, []);
            await StopConfirmation(device);
            await Arm(device);
            var status = await Status();
            Check(!status.GetProperty("supported").GetBoolean() && status.GetProperty("capabilities").EnumerateArray().All(c => !c.GetProperty("advertised").GetBoolean()),
                "Old revision shows no capabilities");
            foreach (var action in new[] { "capability/camera/enable", "capability/headTouch/enable", "capability/camera/recover", "camera/capture" })
                Check(await Post(device, action) == "notSupported", "Old revision refuses " + action);
            await RefusedUpgrade(client);
            await device.Silent(200, "Old revision receives no new frame");
            await device.Send("device.headTouch", new() { ["eventId"] = Guid.NewGuid(), ["grantId"] = Guid.NewGuid(), ["zone"] = 1, ["heldMs"] = 10, ["uptimeMs"] = device.Uptime });
            await device.Closed(WebSocketCloseStatus.PolicyViolation, "Old revision capability input");
        }
    }

    // The robot's own ACK is the only proof of a Stop, with or without a capability.
    private async Task StopConfirmation(ProbeDevice device)
    {
        var session = device.Session.ToString("D");
        Check(await StopState() == "none", "Fresh session has no Stop");
        Check(await Code("stop", session) == HttpStatusCode.Accepted, "Stop without arm");
        await Until(async () => await StopState() == "confirmed", "The acknowledged disarmed control confirms a Stop without arm");
        await Arm(device);
        Check(await StopState() == "none", "Arm ends the previous Stop");
        Check(await Code("stop", session) == HttpStatusCode.Accepted, "Stop accepted");
        var stop = await device.Receive();
        Check(await StopState() == "pending" && !(await Status()).GetProperty("armed").GetBoolean(), "Stop is not confirmed before its ACK");
        Check(await Code("arm", session) == HttpStatusCode.Conflict, "Arm waits for the Stop ACK");
        await Task.Delay(300, token);
        Check(await StopState() == "pending", "Time does not confirm a Stop");
        await device.AckControl(stop, false);
        await Until(async () => await StopState() == "confirmed", "Stop ACK");

        // A Stop that overtakes the ACK of an arm is not confirmed by that ACK.
        await Until(async () => await Code("arm", session) == HttpStatusCode.Accepted, "Arm again");
        var arm = await device.Receive();
        Check(await Code("stop", session) == HttpStatusCode.Accepted, "Stop during arm");
        stop = await device.Receive();
        await device.AckControl(arm, true);
        await Task.Delay(100, token);
        Check(await StopState() == "pending", "A late arm ACK confirms nothing");
        await device.AckControl(stop, false);
        await Until(async () => await StopState() == "confirmed", "Second Stop ACK");
    }

    private async Task RejectedHellos()
    {
        foreach (var (revision, optional) in new (string, string[])[] {
            (GatewaySettings.EffectsWireRevision, ["camera"]), (Revision, ["camera", "headTouch"]), (Revision, ["camera", "camera"]), (Revision, ["rgb"]), (new string('0', 64), ["camera"]) })
        {
            await Gone();
            await using var device = await ProbeDevice.Connect(client, wire, deviceId, revision, optional, token);
            await device.Closed(WebSocketCloseStatus.PolicyViolation, "Hello " + string.Join(',', optional));
        }
    }

    private async Task HeadTouchAndOrigin()
    {
        await using var device = await Open(Revision, All);
        await device.Silent(300, "Startup sends no grant");
        await StopConfirmation(device);
        var status = await Status();
        Check(status.GetProperty("supported").GetBoolean() && !status.GetProperty("simulated").GetBoolean() && !status.GetProperty("armed").GetBoolean() &&
            status.GetProperty("sessionId").GetGuid() == device.Session, "Fresh overview");
        Check(status.GetProperty("capabilities").EnumerateArray().Select(c => c.GetProperty("name").GetString()).SequenceEqual(All) &&
            status.GetProperty("capabilities").EnumerateArray().All(c => c.GetProperty("advertised").GetBoolean() && c.GetProperty("state").GetString() == "off"), "All advertised and off");
        Check(await Post(device, "capability/headTouch/enable") == "disarmed", "Grant needs arm");
        Check(await Code("capability/camera/enable", null) == HttpStatusCode.BadRequest, "Session header required");
        Check(await Code("capability/camera/enable", "invalid") == HttpStatusCode.BadRequest, "Session header strict");
        Check(await Code("capability/camera/enable", Guid.NewGuid().ToString("D")) == HttpStatusCode.Conflict, "Other session refused");
        Check(await Code("capability/rgb/enable", device.Session.ToString("D")) == HttpStatusCode.NotFound, "Unknown capability");
        Check(await Code("capability/camera/arm", device.Session.ToString("D")) == HttpStatusCode.NotFound, "Unknown action");
        Check(await Code("capability/camera/enable", device.Session.ToString("D"), HttpMethod.Get) == HttpStatusCode.BadRequest, "Actions need POST");
        using (var anonymous = new HttpClient(new HttpClientHandler { UseProxy = false }))
            foreach (var path in new[] { "capabilities", "camera/snapshot" })
                Check((await anonymous.GetAsync(new Uri(local, "/device/operator/" + path), token)).StatusCode == HttpStatusCode.Unauthorized, "Credential required");

        await Arm(device);
        var look = await device.Receive();
        Check(Type(look) == "gateway.grant" && look.GetProperty("command").GetProperty("capability").GetString() == "idleMotion", "Arm lets the robot look around");
        await device.Ack(look, "idleMotion");
        await device.Silent(1_500, "Arm enables nothing else");
        foreach (var name in new[] { "speaker", "microphone" })
            Check(await Post(device, $"capability/{name}/enable") == "notImplemented", name + " refused");
        await device.Send("device.touch", new() { ["eventId"] = Guid.NewGuid(), ["surface"] = "lcd", ["gesture"] = "tap", ["uptimeMs"] = device.Uptime });
        await AckDisplay(device, await device.Receive());
        await device.Silent(300, "LCD touch enables nothing");

        var grant = await Enable(device, "headTouch", 300_000);
        await Task.Delay(2_100, token); // shared touch cooldown and display slot
        var mood = (await Json("/api/state")).GetProperty("mood").GetInt32();
        var touch = Guid.NewGuid();
        await device.Send("device.headTouch", new() { ["eventId"] = touch, ["grantId"] = grant, ["zone"] = 2, ["heldMs"] = 180, ["uptimeMs"] = device.Uptime + 1 });
        await device.Silent(300, "The robot keeps its own face for a head touch");
        Check(await Mood() == mood, "The touch event alone leaves the mood to the robot's own report");
        await Report(7, "pleased");
        await device.Silent(700, "A report asks for nothing");
        Check(await Mood() == mood, "The first report only tells where the count stands");
        await Report(8, "pleased");
        await device.Silent(700, "A petting asks for nothing");
        Check(await Mood() == mood + 4, "Nice petting lifts the mood");
        await Report(9, "annoyed");
        await device.Silent(300, "An annoyed robot asks for nothing");
        Check(await Mood() == mood - 1, "Too much petting lowers it");
        await device.Send("device.headTouch", new() { ["eventId"] = touch, ["grantId"] = grant, ["zone"] = 3, ["heldMs"] = 1, ["uptimeMs"] = device.Uptime + 1 });
        await device.Send("device.headTouch", new() { ["eventId"] = Guid.NewGuid(), ["grantId"] = Guid.NewGuid(), ["zone"] = 3, ["heldMs"] = 1, ["uptimeMs"] = device.Uptime + 1 });
        await device.Silent(300, "Head touch enables nothing");
        var head = (await Status()).GetProperty("headTouch");
        Check(head.GetProperty("count").GetInt64() == 1 && head.GetProperty("lastZone").GetInt32() == 2 && head.GetProperty("lastHeldMs").GetInt32() == 180,
            "Duplicate and foreign grant touches ignored");
        Check((await Json("/device/operator/status")).GetProperty("touchCount").GetInt64() == 1, "LCD counter unchanged by head touch");
        await device.SendBinary();
        await device.Closed(WebSocketCloseStatus.InvalidMessageType, "Binary on control");

        async Task<int> Mood() => (await Json("/api/state")).GetProperty("mood").GetInt32();
        Task Report(uint pets, string feeling) => device.Send("device.state", new() { ["sceneRevision"] = 0, ["pose"] = "neutral", ["source"] = "own",
            ["talking"] = false, ["rest"] = "awake", ["move"] = "none", ["feeling"] = feeling, ["pets"] = pets, ["uptimeMs"] = device.Uptime + 1 });
    }

    private async Task MediaAndStop()
    {
        await using var device = await Open(Revision, ["headTouch", "camera"]);
        await Arm(device);
        Check(await Post(device, "camera/capture") == "off", "Capture needs a grant");
        await RefusedUpgrade(wrongClient);
        var grant = await Enable(device, "camera", 60_000);
        Check(await Post(device, "camera/capture") == "mediaUnavailable", "Capture needs media");
        foreach (var (field, value) in new (string, JsonNode)[] { ("sessionId", Guid.NewGuid()), ("deviceId", Guid.NewGuid()), ("bootId", Guid.NewGuid()),
            ("grantId", Guid.NewGuid()), ("contractHash", new string('1', 64)), ("token", "x") })
        {
            var hello = device.MediaHello(grant);
            hello[field] = value;
            var (socket, refused) = await device.OpenMedia(client, wire, hello);
            Check(refused is null && socket.CloseStatus == WebSocketCloseStatus.PolicyViolation, "Media mismatch " + field);
            socket.Dispose();
        }
        Check(!(await Camera()).GetProperty("mediaConnected").GetBoolean() && (await State("camera")).GetProperty("state").GetString() == "on", "Refused media changes nothing");
        var (media, welcome) = await device.OpenMedia(client, wire, device.MediaHello(grant));
        var echo = device.MediaHello(grant);
        echo["type"] = "media.welcome";
        Check(welcome is { } w && JsonNode.DeepEquals(JsonNode.Parse(w.GetRawText()), echo), "Media welcome echoes the binding");
        await Until(async () => (await Camera()).GetProperty("mediaConnected").GetBoolean(), "Media attached");

        // Stop during a transfer.
        var capture = await Capture(device, grant);
        await ProbeDevice.SendChunks(media, Id(capture), 0, 10, token);
        Check((await State("camera")).GetProperty("busy").GetBoolean() && await Post(device, "camera/capture") == "busy", "One operation");
        Check(await Code("stop", device.Session.ToString("D")) == HttpStatusCode.Accepted, "Stop accepted");
        var stop = await device.Receive();
        Check((await State("camera")).GetProperty("state").GetString() == "uncertain" && await StopState() == "pending", "Not shown as off before the Stop ACK");
        await device.AckControl(stop, false);
        await device.End(capture, "canceled", "stop", 40_720);
        await ProbeDevice.SendChunks(media, Id(capture), 10, 38, token);
        await Until(async () => (await State("camera")).GetProperty("state").GetString() == "off", "Stop ACK");
        Check((await Snapshot(device)).StatusCode == HttpStatusCode.NotFound && (await State("camera")).GetProperty("lastResult").GetProperty("reason").GetString() == "stop",
            "Stopped transfer leaves no image");
        Check((await Camera()).GetProperty("mediaConnected").GetBoolean(), "Late chunks were discarded, not fatal");

        // A new grant and one complete picture on the same connection.
        await Arm(device);
        grant = await Enable(device, "camera", 60_000);
        capture = await Capture(device, grant);
        await ProbeDevice.SendChunks(media, Id(capture), 0, 38, token);
        Check((await Snapshot(device)).StatusCode == HttpStatusCode.NotFound, "No image before the End");
        await device.End(capture, "completed", null, 153_600);
        await Until(async () => (await Camera()).GetProperty("snapshotId").ValueKind == JsonValueKind.String, "Snapshot ready");
        using (var image = await Snapshot(device))
        {
            var bytes = await image.Content.ReadAsByteArrayAsync(token);
            Check(image.StatusCode == HttpStatusCode.OK && image.Content.Headers.ContentType?.MediaType == "image/bmp" && image.Headers.CacheControl?.NoStore == true &&
                image.Headers.GetValues("X-Companion-Snapshot").Single() == Id(capture).ToString("D") && bytes.Length == 230_454 && bytes[54] == 255, "Snapshot response");
        }
        Check(await Code("camera/snapshot", Guid.NewGuid().ToString("D"), HttpMethod.Get) == HttpStatusCode.Conflict &&
            await Code("camera/snapshot", null, HttpMethod.Get) == HttpStatusCode.BadRequest, "Snapshot needs the exact session");

        // The global Stop changes the generation and drops the image.
        using (var sent = await http.PostAsJsonAsync(new Uri(local, "/api/sim/events"), new { v = 1, id = Guid.NewGuid(), correlationId = Guid.NewGuid(),
            source = "simulator", type = "control.stop", ts = DateTimeOffset.UtcNow.ToString("O"), payload = new { } }, token))
            Check(sent.IsSuccessStatusCode, "Global Stop");
        stop = await device.Receive();
        Check(await StopState() == "pending", "Global Stop needs the ACK too");
        await device.AckControl(stop, false);
        await Until(async () => await StopState() == "confirmed", "Global Stop ACK");
        Check((await State("camera")).GetProperty("state").GetString() == "off", "Generation change ends the grant");
        Check((await Snapshot(device)).StatusCode == HttpStatusCode.NotFound, "Stop drops the image");
        Resume();
        await device.AckControl(await device.Receive(), false);
        await device.Silent(300, "Resume restores nothing");

        // Chunks later than the discard window close only the media connection.
        await Task.Delay(1_700, token);
        await ProbeDevice.SendChunks(media, Id(capture), 0, 1, token);
        await MediaClosed(media, "Unexpected chunk closes media");
        await Arm(device);

        // Losing media ends the grant, control continues.
        grant = await Enable(device, "camera", 60_000);
        (media, _) = await device.OpenMedia(client, wire, device.MediaHello(grant));
        await Until(async () => (await Camera()).GetProperty("mediaConnected").GetBoolean(), "Second media");
        await media.SendAsync("{}"u8.ToArray(), WebSocketMessageType.Text, true, token);
        await MediaClosed(media, "Text on media", WebSocketCloseStatus.InvalidMessageType);
        var revoke = await device.Receive();
        Check(Type(revoke) == "gateway.revoke" && revoke.EnumerateObject().Count() == 8 && revoke.GetProperty("grantId").GetGuid() == grant, "Media loss revokes");
        await device.Ack(revoke, "camera");
        await Until(async () => (await State("camera")).GetProperty("state").GetString() == "off", "Media loss ends the grant");
        Check((await Json("/device/operator/status")).GetProperty("armed").GetBoolean(), "Control survives media loss");
    }

    private async Task Uncertainty()
    {
        Guid first;
        await using (var device = await Open(Revision, ["camera"]))
        {
            first = device.Session;
            await Arm(device);
            Check(await Post(device, "capability/camera/enable") is null, "Grant accepted");
            var lost = await device.Receive();
            var revoke = await device.Receive();
            Check(Type(revoke) == "gateway.revoke" && revoke.GetProperty("grantId").GetGuid() == Id(lost), "Lost ACK is revoked, never resent");
            Check((await State("camera")).GetProperty("state").GetString() == "uncertain" && await Post(device, "capability/camera/enable") == "uncertain", "Uncertain blocks");
            await device.Ack(lost, "camera");
            await device.Silent(100, "Late ACK sends nothing");
            Check((await State("camera")).GetProperty("state").GetString() == "uncertain", "Late ACK changes nothing");
            await device.Closed(WebSocketCloseStatus.PolicyViolation, "Missing revoke ACK");
        }
        await using (var device = await Open(Revision, ["camera"]))
        {
            await Arm(device);
            Check(await Code("stop", device.Session.ToString("D")) == HttpStatusCode.Accepted, "Stop accepted");
            await device.Receive();
            await device.Closed(WebSocketCloseStatus.PolicyViolation, "Missing Stop ACK");
            await Gone();
            Check(await StopState() == "none", "A lost session never confirms a Stop");
        }
        await using var next = await Open(Revision, ["camera"]);
        Check(next.Session != first && await Code("capability/camera/enable", first.ToString("D")) == HttpStatusCode.Conflict, "Old session cannot grant");
        await next.Silent(300, "Reconnect sends no grant");
        Check((await State("camera")).GetProperty("state").GetString() == "off", "Reconnect starts off");
    }

    private async Task MissingEnd()
    {
        await using var device = await Open(Revision, ["camera"]);
        await Arm(device);
        var grant = await Enable(device, "camera", 60_000);
        var (media, _) = await device.OpenMedia(client, wire, device.MediaHello(grant));
        await Until(async () => (await Camera()).GetProperty("mediaConnected").GetBoolean(), "Media attached");
        var capture = await Capture(device, grant);
        await ProbeDevice.SendChunks(media, Id(capture), 0, 38, token);
        await device.AckControl(await device.Receive(), false);
        await Until(async () => (await State("camera")).GetProperty("state").GetString() == "off", "Missing End leads to Stop");
        Check((await State("camera")).GetProperty("lastResult").GetProperty("reason").GetString() == "noEnd" &&
            (await Snapshot(device)).StatusCode == HttpStatusCode.NotFound, "Missing End reason");
        media.Dispose();
    }

    private async Task<ProbeDevice> Open(string revision, string[] optional)
    {
        await Gone();
        var device = await ProbeDevice.Connect(client, wire, deviceId, revision, optional, token);
        await device.Start();
        return device;
    }

    private async Task Gone()
    {
        await Until(async () => !(await Json("/device/operator/status")).GetProperty("connected").GetBoolean(), "Previous session closed");
        await Task.Delay(100, token);
    }

    private async Task Arm(ProbeDevice device)
    {
        await Until(async () => await Code("arm", device.Session.ToString("D")) == HttpStatusCode.Accepted, "Arm");
        await device.AckControl(await device.Receive(), true);
        await Until(async () => (await Json("/device/operator/status")).GetProperty("armed").GetBoolean(), "Armed");
    }

    private async Task<Guid> Enable(ProbeDevice device, string name, int duration)
    {
        Check(await Post(device, $"capability/{name}/enable") is null, "Enable " + name);
        var frame = await device.Receive();
        var command = frame.GetProperty("command");
        Check(Type(frame) == "gateway.grant" && frame.EnumerateObject().Count() == 7 && command.EnumerateObject().Count() == 9 &&
            command.GetProperty("capability").GetString() == name && command.GetProperty("durationMs").GetInt32() == duration &&
            command.GetProperty("ttlMs").GetInt32() == 2000 && frame.GetProperty("remainingMs").GetInt32() is > 10 and <= 2000, "Grant frame " + name);
        Check((await State(name)).GetProperty("state").GetString() == "pending", "Grant pending until the ACK");
        await device.Ack(frame, name);
        await Until(async () => (await State(name)).GetProperty("state").GetString() == "on", "Grant applied");
        return Id(frame);
    }

    private async Task<JsonElement> Capture(ProbeDevice device, Guid grant)
    {
        Check(await Post(device, "camera/capture") is null, "Capture accepted");
        var frame = await device.Receive();
        Check(Type(frame) == "device.capture" && frame.GetProperty("command").GetProperty("grantId").GetGuid() == grant &&
            frame.GetProperty("command").GetProperty("profile").GetString() == "qvgaRgb565", "Capture frame");
        await device.Ack(frame, "camera");
        await Until(async () => (await State("camera")).GetProperty("lastResult").GetProperty("result").GetString() == "running", "Capture running");
        return frame;
    }

    private static async Task AckDisplay(ProbeDevice device, JsonElement frame)
    {
        Check(Type(frame) == "device.reaction", "Reaction, got " + Type(frame));
        var fields = device.AckFields(frame, "");
        fields.Remove("capability");
        await device.Send("device.ack", fields);
    }

    private async Task RefusedUpgrade(Func<ClientWebSocket> connect)
    {
        using var socket = connect();
        try { await socket.ConnectAsync(new Uri(wire, "/device/v1/media"), token); }
        catch (WebSocketException) { return; }
        throw new InvalidOperationException("Media upgrade must be refused");
    }

    private async Task MediaClosed(ClientWebSocket media, string name, WebSocketCloseStatus expected = WebSocketCloseStatus.PolicyViolation)
    {
        var result = await media.ReceiveAsync(new byte[64], token);
        Check(result.MessageType == WebSocketMessageType.Close && media.CloseStatus == expected, $"{name}: {media.CloseStatus}");
        media.Dispose();
    }

    private async Task<string?> StopState() => (await Status()).GetProperty("stop").GetString();

    private void Resume() => simulation.Process(new(Guid.NewGuid(), Guid.NewGuid(), DateTimeOffset.UtcNow, PetEventKind.Resume), token);
    private static Guid Id(JsonElement frame) => frame.GetProperty("command").GetProperty("id").GetGuid();
    private static string? Type(JsonElement frame) => frame.GetProperty("type").GetString();
    private Task<JsonElement> Status() => Json("/device/operator/capabilities");
    private async Task<JsonElement> Camera() => (await Status()).GetProperty("camera");
    private async Task<JsonElement> State(string name) =>
        (await Status()).GetProperty("capabilities").EnumerateArray().Single(c => c.GetProperty("name").GetString() == name);

    private async Task<JsonElement> Json(string path)
    {
        using var document = JsonDocument.Parse(await http.GetByteArrayAsync(new Uri(local, path), token));
        return document.RootElement.Clone();
    }

    private async Task<HttpResponseMessage> Request(string action, string? session, HttpMethod method)
    {
        using var request = new HttpRequestMessage(method, new Uri(local, "/device/operator/" + action));
        if (session is not null) request.Headers.Add("X-Companion-Session", session);
        return await http.SendAsync(request, token);
    }

    private async Task<HttpStatusCode> Code(string action, string? session, HttpMethod? method = null)
    {
        using var response = await Request(action, session, method ?? HttpMethod.Post);
        return response.StatusCode;
    }

    private Task<HttpResponseMessage> Snapshot(ProbeDevice device) => Request("camera/snapshot", device.Session.ToString("D"), HttpMethod.Get);

    // Null when accepted, otherwise the refusal reason.
    private async Task<string?> Post(ProbeDevice device, string action)
    {
        using var response = await Request(action, device.Session.ToString("D"), HttpMethod.Post);
        using var document = JsonDocument.Parse(await response.Content.ReadAsByteArrayAsync(token));
        var root = document.RootElement;
        var accepted = root.GetProperty("accepted").GetBoolean();
        Check(root.EnumerateObject().Count() == 3 && response.StatusCode == (accepted ? HttpStatusCode.Accepted : HttpStatusCode.Conflict) &&
            (root.GetProperty("requestId").ValueKind == JsonValueKind.String) == accepted, "Reply shape");
        return accepted ? null : root.GetProperty("reason").GetString();
    }

    private async Task Until(Func<Task<bool>> condition, string name)
    {
        for (var attempt = 0; attempt < 150; attempt++) { if (await condition()) return; await Task.Delay(20, token); }
        throw new InvalidOperationException(name);
    }
}
