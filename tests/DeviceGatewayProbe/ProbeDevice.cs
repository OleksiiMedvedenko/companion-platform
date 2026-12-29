using System.Buffers.Binary;
using System.Net.WebSockets;
using System.Text.Json;
using System.Text.Json.Nodes;

// A scripted device on real sockets. Heartbeats run by themselves, everything else is explicit.
internal sealed class ProbeDevice : IAsyncDisposable
{
    private readonly ClientWebSocket _control;
    private readonly SemaphoreSlim _write = new(1, 1);
    private readonly CancellationTokenSource _lifetime;
    private readonly Guid _device, _boot = Guid.NewGuid();
    private readonly string _revision;
    private Task _beating = Task.CompletedTask;
    private int _seq = 1;
    internal Guid Session { get; private set; }
    internal long Uptime { get; private set; } = 100;

    private ProbeDevice(ClientWebSocket control, Guid device, string revision, CancellationToken token)
    {
        (_control, _device, _revision) = (control, device, revision);
        _lifetime = CancellationTokenSource.CreateLinkedTokenSource(token);
    }

    internal static async Task<ProbeDevice> Connect(Func<ClientWebSocket> client, Uri uri, Guid device, string revision,
        string[] optional, CancellationToken token)
    {
        var probe = new ProbeDevice(client(), device, revision, token);
        // The gateway needs a moment to release the previous session.
        await probe._control.ConnectAsync(new Uri(uri, "/device/v1/ws"), token);
        await probe.Write(new JsonObject { ["v"] = 1, ["type"] = "device.hello", ["seq"] = 1, ["deviceId"] = device, ["bootId"] = probe._boot,
            ["contractHash"] = revision, ["capabilities"] = new JsonArray([.. new[] { "lcd", "lcdTouch" }.Concat(optional).Select(n => (JsonNode)n)]) });
        return probe;
    }

    // Welcome, first heartbeat and the initial disarmed control.
    internal async Task Start()
    {
        var welcome = await Receive();
        CapabilityProbe.Check(Type(welcome) == "gateway.welcome" && welcome.GetProperty("contractHash").GetString() == _revision, "Welcome");
        Session = welcome.GetProperty("sessionId").GetGuid();
        _beating = Beat();
        await AckControl(await Receive(), false);
    }

    private async Task Beat()
    {
        try
        {
            while (true)
            {
                await Send("device.heartbeat", new() { ["uptimeMs"] = Uptime += 100, ["freeHeap"] = 344656, ["freePsram"] = 8230096 });
                await Task.Delay(500, _lifetime.Token);
            }
        }
        catch (Exception error) when (error is OperationCanceledException or WebSocketException or ObjectDisposedException or IOException) { }
    }

    internal async Task Send(string type, JsonObject fields)
    {
        await _write.WaitAsync(_lifetime.Token);
        try
        {
            var frame = new JsonObject { ["v"] = 1, ["type"] = type, ["seq"] = ++_seq, ["sessionId"] = Session };
            foreach (var (name, value) in fields) frame[name] = value?.DeepClone();
            await Write(frame);
        }
        finally { _write.Release(); }
    }

    internal Task SendBinary() => _control.SendAsync(new byte[26], WebSocketMessageType.Binary, true, _lifetime.Token);
    private Task Write(JsonNode frame) =>
        _control.SendAsync(JsonSerializer.SerializeToUtf8Bytes(frame), WebSocketMessageType.Text, true, _lifetime.Token);

    // A heartbeat echo, or a scene that only tells the mood: no voice, no joystick.
    private static bool Quiet(JsonElement frame) => Type(frame) == "gateway.heartbeat" || (Type(frame) == "gateway.scene" &&
        !frame.GetProperty("talking").GetBoolean() && frame.GetProperty("stickYaw").GetInt32() == 100 &&
        frame.GetProperty("stickPitch").GetInt32() == 100);

    // The next frame that asks for something.
    internal async Task<JsonElement> Receive()
    {
        while (true)
        {
            var frame = await ReceiveAny(_control, _lifetime.Token) ?? throw new InvalidOperationException($"Unexpected close {_control.CloseStatus}");
            if (!Quiet(frame)) return frame;
        }
    }

    internal async Task Silent(int milliseconds, string name)
    {
        // Canceling a receive would abort the socket, so an unfinished one is kept for the next caller.
        await Task.Delay(milliseconds, _lifetime.Token);
        while (await ReceiveBefore() is { } frame) CapabilityProbe.Check(Quiet(frame), $"{name}: {Type(frame)}");
    }

    private Task<JsonElement?>? _early;
    private async Task<JsonElement?> ReceiveBefore()
    {
        _early ??= ReceiveAny(_control, _lifetime.Token);
        if (await Task.WhenAny(_early, Task.Delay(50, _lifetime.Token)) != _early) return null;
        var frame = await _early;
        _early = null;
        return frame;
    }

    private async Task<JsonElement?> ReceiveAny(ClientWebSocket socket, CancellationToken token)
    {
        if (socket == _control && _early is { } early) { _early = null; return await early; }
        var buffer = new byte[4096];
        var used = 0;
        while (true)
        {
            var result = await socket.ReceiveAsync(buffer.AsMemory(used), token);
            if (result.MessageType == WebSocketMessageType.Close) return null;
            CapabilityProbe.Check(result.MessageType == WebSocketMessageType.Text, "Text frame");
            used += result.Count;
            if (!result.EndOfMessage) continue;
            using var json = JsonDocument.Parse(buffer.AsMemory(0, used));
            return json.RootElement.Clone();
        }
    }

    internal async Task Closed(WebSocketCloseStatus expected, string name)
    {
        try
        {
            while (await ReceiveAny(_control, _lifetime.Token) is { } frame)
                CapabilityProbe.Check(Quiet(frame), $"{name}: unexpected {Type(frame)}");
        }
        // The Host aborts right after its close frame, so the reset can overtake the frame.
        catch (WebSocketException error) when (error.WebSocketErrorCode == WebSocketError.ConnectionClosedPrematurely) { return; }
        CapabilityProbe.Check(_control.CloseStatus == expected, $"{name}: {_control.CloseStatus}");
    }

    internal async Task AckControl(JsonElement frame, bool armed)
    {
        CapabilityProbe.Check(Type(frame) == "gateway.control" && frame.GetProperty("armed").GetBoolean() == armed, $"Control armed={armed}, got {Type(frame)}");
        Generation = frame.GetProperty("outputGeneration").GetInt64();
        await Send("device.ack", new() { ["controlSeq"] = frame.GetProperty("seq").GetUInt32(), ["controlRevision"] = frame.GetProperty("controlRevision").GetUInt32(),
            ["outputGeneration"] = Generation, ["result"] = "applied" });
    }

    internal JsonObject AckFields(JsonElement frame, string capability, string result = "applied", string? reason = null)
    {
        var command = frame.TryGetProperty("command", out var inner) ? inner : frame;
        var fields = new JsonObject { ["commandId"] = command.GetProperty("id").GetGuid(), ["correlationId"] = command.GetProperty("correlationId").GetGuid(),
            ["capability"] = capability, ["outputGeneration"] = command.TryGetProperty("outputGeneration", out var generation) ? generation.GetInt64() : Generation, ["result"] = result };
        if (reason is not null) fields["reason"] = reason;
        return fields;
    }

    // The revoke frame carries no generation, so its ACK repeats the current one.
    private long Generation { get; set; }

    internal Task Ack(JsonElement frame, string capability, string result = "applied", string? reason = null) =>
        Send("device.capabilityAck", AckFields(frame, capability, result, reason));

    internal Task End(JsonElement frame, string result, string? reason, int bytes)
    {
        var fields = AckFields(frame, "camera", result, reason);
        fields["mediaBytes"] = bytes;
        return Send("device.capabilityEnd", fields);
    }

    internal JsonObject MediaHello(Guid grant) => new() { ["v"] = 1, ["type"] = "media.hello", ["seq"] = 1, ["sessionId"] = Session, ["deviceId"] = _device,
        ["bootId"] = _boot, ["grantId"] = grant, ["contractHash"] = _revision };

    internal async Task<(ClientWebSocket Socket, JsonElement? Welcome)> OpenMedia(Func<ClientWebSocket> client, Uri uri, JsonObject hello)
    {
        var socket = client();
        await socket.ConnectAsync(new Uri(uri, "/device/v1/media"), _lifetime.Token);
        await socket.SendAsync(JsonSerializer.SerializeToUtf8Bytes(hello), WebSocketMessageType.Text, true, _lifetime.Token);
        return (socket, await ReceiveAny(socket, _lifetime.Token));
    }

    internal static async Task SendChunks(ClientWebSocket media, Guid command, int from, int to, CancellationToken token)
    {
        for (var index = from; index < to; index++)
        {
            var final = index == 37;
            var chunk = new byte[24 + (final ? 2936 : 4072)];
            (chunk[0], chunk[1], chunk[2]) = (1, 1, final ? (byte)1 : (byte)0);
            BinaryPrimitives.WriteUInt32BigEndian(chunk.AsSpan(4), (uint)index);
            command.TryWriteBytes(chunk.AsSpan(8), bigEndian: true, out _);
            chunk.AsSpan(24).Fill(0xff);
            await media.SendAsync(chunk, WebSocketMessageType.Binary, true, token);
        }
    }

    private static string? Type(JsonElement frame) => frame.GetProperty("type").GetString();

    public async ValueTask DisposeAsync()
    {
        await _lifetime.CancelAsync();
        await _beating;
        _control.Dispose();
        _write.Dispose();
        _lifetime.Dispose();
    }
}
