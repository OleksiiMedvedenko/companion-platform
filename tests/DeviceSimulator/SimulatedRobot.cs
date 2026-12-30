using System.Buffers.Binary;
using System.Net.WebSockets;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading.Channels;
using Companion.Host.Device;

internal enum SimulatedFault { None, SlowCamera, CameraFailure, CameraLocked, Disconnect, LostReply }

// Device side of contracts/device/v2-capabilities for head touch, camera
// and head motion. It follows the wire rules but proves nothing about firmware, timing or hardware.
internal sealed class SimulatedRobot(RunFolder run, Action<string> log, int idleMinMs = 6000, int idleMaxMs = 20_000)
{
    private readonly Guid _boot = Guid.NewGuid();
    private bool _cameraFault, _cameraLocked; // locked: only a restart of the simulator helps
    private int _photos, _reactions, _looks;
    private volatile Session? _session;
    private int _fault;
    private int IdleMinMs => idleMinMs;
    private int IdleMaxMs => idleMaxMs;

    // One shot: used up by the next photo or, for a lost reply, the next enable or photo.
    internal SimulatedFault Fault { get => (SimulatedFault)Volatile.Read(ref _fault); set => Volatile.Write(ref _fault, (int)value); }
    internal int Photos => _photos;
    internal Guid LastReaction { get; private set; } // correlation id
    internal int Reactions => Volatile.Read(ref _reactions);

    internal int Looks => Volatile.Read(ref _looks);
    private volatile string _face = "", _gesture = "";
    internal string Face => _face; // "style RRGGBB pose" and "talking"
    internal string Gesture => _gesture;

    private volatile int _mood = 50;
    internal int Mood => _mood; // as the Host told it
    internal void TouchHead(int zone) => _session?.Post(new HeadTouched(zone));

    private bool Use(params SimulatedFault[] faults)
    {
        var current = Fault;
        if (!faults.Contains(current)) return false;
        Fault = SimulatedFault.None;
        return true;
    }

    internal async Task RunAsync(CancellationToken token)
    {
        while (!token.IsCancellationRequested)
        {
            try
            {
                await using var session = new Session(this, token);
                await session.RunAsync();
            }
            catch (Exception error) when (error is WebSocketException or IOException or OperationCanceledException or ChannelClosedException) { }
            _session = null;
            if (token.IsCancellationRequested) return;
            log("Robot disconnected. Reconnecting; everything is disabled again.");
            try { await Task.Delay(1000, token); }
            catch (OperationCanceledException) { return; }
        }
    }

    private abstract record Event;
    private sealed record Received(JsonElement Frame) : Event;
    private sealed record Tick : Event;
    private sealed record HeadTouched(int Zone) : Event;
    private sealed record CameraReady(Capture Capture) : Event;
    private sealed record TransferEnded(Capture Capture, string Outcome) : Event;
    private sealed record MediaOpened(ClientWebSocket Socket, Guid Grant) : Event;
    private sealed record MediaLost(ClientWebSocket Socket) : Event;
    private sealed record ControlLost : Event;

    private sealed class Capture(JsonElement command, bool slow, bool fail, bool disconnect)
    {
        internal JsonElement Command { get; } = command;
        internal bool View { get; } = command.GetProperty("profile").GetString() == "qvgaJpegView";
        internal bool Slow { get; } = slow;
        internal bool Fail { get; } = fail;
        internal bool Disconnect { get; } = disconnect;
        internal volatile bool Canceled;
        internal volatile int SentBytes;
        internal bool Started { get; set; }
    }

    private sealed record Move(JsonElement Command, long DoneAt, string Permission);

    // All state is owned by the single event loop. Other tasks only post events.
    private sealed class Session(SimulatedRobot robot, CancellationToken token) : IAsyncDisposable
    {
        private readonly Channel<Event> _events = Channel.CreateBounded<Event>(256);
        private readonly CancellationTokenSource _lifetime = CancellationTokenSource.CreateLinkedTokenSource(token);
        private readonly ClientWebSocket _control = Client(robot);
        private readonly HashSet<Guid> _ids = [];
        private readonly Dictionary<string, (Guid Id, long Until)> _grants = [];
        private readonly long _started = Environment.TickCount64;
        private Guid _id;
        private uint _seq = 1, _heartbeat, _anchor;
        private long _heartbeatAt = -10_000, _anchorAt, _touchedAt = -10_000, _generation;
        private bool _armed, _faultsSent;
        private ClientWebSocket? _media;
        private Capture? _capture;
        private Move? _move;
        private long _nextLook;
        private bool _muted = true;
        private uint _scene;
        private long _talkUntil, _reportedAt = -10_000;
        private bool _talking;
        private string _talkPose = "neutral";
        private (int Yaw, int Pitch) _stick;
        private long _stickUntil;
        private bool Steering => Now < _stickUntil && _armed && !_muted && _grants.ContainsKey("motion") && _move is null;
        private (uint, string, bool, string, string, uint) _reported;
        private uint _pets;
        private double _petted; // fades, like on the robot
        private long _petFadedAt;
        private string Feeling => _petted < 4 ? "pleased" : _petted < 5.5 ? "enough" : _petted < 8 ? "annoyed" : "offended";

        private long Now => Environment.TickCount64 - _started;
        internal void Post(Event item) => _events.Writer.TryWrite(item);

        private static ClientWebSocket Client(SimulatedRobot robot)
        {
            var socket = new ClientWebSocket();
            socket.Options.Proxy = null;
            socket.Options.SetRequestHeader("Authorization", "Bearer " + robot.Run.DeviceToken);
            socket.Options.RemoteCertificateValidationCallback = (_, certificate, _, errors) => robot.Run.Trusts(certificate, errors);
            return socket;
        }

        internal async Task RunAsync()
        {
            await _control.ConnectAsync(Address("ws"), _lifetime.Token);
            await Write(_control, new JsonObject { ["v"] = 1, ["type"] = "device.hello", ["seq"] = 1, ["deviceId"] = robot.Run.DeviceId, ["bootId"] = robot._boot,
                ["contractHash"] = GatewaySettings.CapabilityWireRevision, ["capabilities"] = new JsonArray("lcd", "lcdTouch", "headTouch", "camera", "motion", "idleMotion") });
            var welcome = await Read(_control) ?? throw new IOException("Gateway refused the simulated robot.");
            _id = welcome.GetProperty("sessionId").GetGuid();
            robot._session = this;
            robot.Log("Robot connected. Arm it before enabling anything.");
            _ = Listen();
            _ = Clock();
            await foreach (var item in _events.Reader.ReadAllAsync(_lifetime.Token))
            {
                if (item is ControlLost) return;
                await Handle(item);
            }
        }

        private Uri Address(string name) => new($"wss://127.0.0.1:{robot.Run.DevicePort}/device/v1/{name}");

        private async Task Listen()
        {
            try
            {
                while (await Read(_control) is { } frame) await _events.Writer.WriteAsync(new Received(frame), _lifetime.Token);
            }
            catch (Exception error) when (error is WebSocketException or IOException or OperationCanceledException or ObjectDisposedException) { }
            Post(new ControlLost());
        }

        private async Task Clock()
        {
            try { while (true) { Post(new Tick()); await Task.Delay(50, _lifetime.Token); } }
            catch (Exception error) when (error is OperationCanceledException or ObjectDisposedException) { }
        }

        private async Task Handle(Event item)
        {
            switch (item)
            {
                case Tick: await Advance(); break;
                case Received received: await Receive(received.Frame); break;
                case HeadTouched touch: await Touch(touch.Zone); break;
                case CameraReady ready when ready.Capture == _capture: await Start(ready.Capture); break;
                case TransferEnded ended when ended.Capture == _capture: await Finish(ended.Capture, ended.Outcome); break;
                case MediaOpened opened:
                    if (_media is null && _grants.TryGetValue("camera", out var grant) && grant.Id == opened.Grant) _media = opened.Socket;
                    else opened.Socket.Dispose();
                    break;
                case MediaLost lost when lost.Socket == _media:
                    _media = null;
                    _grants.Remove("camera");
                    await Cancel("failed", "mediaLost");
                    break;
            }
        }

        private async Task Advance()
        {
            if (Now - _heartbeatAt >= 1000)
            {
                _heartbeatAt = Now;
                await Send("device.heartbeat", new() { ["uptimeMs"] = Now, ["freeHeap"] = 150_000, ["freePsram"] = 8_000_000 });
                _heartbeat = _seq;
            }
            foreach (var name in _grants.Where(g => Now >= g.Value.Until).Select(g => g.Key).ToArray())
            {
                _grants.Remove(name);
                robot.Log($"{name} permission ran out.");
                if (name == "camera") await Cancel("canceled", "grantExpired");
                if (_move?.Permission == name) await StopMove("grantExpired");
            }
            if (_talking && Now >= _talkUntil) { _talking = false; robot.Log("Mouth stops: nothing more from the PC."); }
            _petted = Math.Max(0, _petted - (Now - _petFadedAt) / 90_000.0);
            _petFadedAt = Now;
            var state = (_scene, _talking ? _talkPose : Feeling == "offended" ? "offended" : "neutral", _talking, _move is { } running ? running.Command.GetProperty("action").GetString()! : Steering ? "steer" : "none", Feeling, _pets);
            if (_faultsSent && Now - _reportedAt >= 500 && state != _reported)
            {
                (_reported, _reportedAt) = (state, Now);
                await Send("device.state", new() { ["sceneRevision"] = state.Item1, ["pose"] = state.Item2, ["source"] = _talking ? "hub" : "own",
                    ["talking"] = _talking, ["rest"] = "awake", ["move"] = state.Item4, ["feeling"] = state.Item5, ["pets"] = state.Item6, ["uptimeMs"] = Now });
            }
            if (_move is { } move && Now >= move.DoneAt)
            {
                _move = null;
                robot.Log("Head move finished, motors off.");
                await SendEnd(move.Command, "motion", 0, "completed", null);
            }
            if (_grants.ContainsKey("idleMotion") && Now >= _nextLook)
            {
                PlanLook();
                // A look that is not possible now is dropped, not made up for.
                if (_move is null && _capture is not { View: false })
                {
                    Interlocked.Increment(ref robot._looks);
                    robot.Log("Companion looks around by itself.");
                }
            }
            if (_media is { } media && !_grants.ContainsKey("camera") && _capture is null)
            {
                _media = null;
                _ = CloseMedia(media);
            }
        }

        private async Task Receive(JsonElement frame)
        {
            switch (frame.GetProperty("type").GetString())
            {
                case "gateway.heartbeat":
                    if (frame.GetProperty("anchorSeq").GetUInt32() != _heartbeat) throw new IOException("Unexpected heartbeat echo.");
                    (_anchor, _anchorAt) = (_heartbeat, _heartbeatAt);
                    if (!_faultsSent && robot._cameraFault) await SendFault();
                    _faultsSent = true;
                    break;
                case "gateway.control": await Control(frame); break;
                case "gateway.revoke": await Revoke(frame); break;
                case "gateway.grant" or "gateway.recover" or "device.capture" or "device.motion": await Request(frame); break;
                case "gateway.scene":
                    var revision = frame.GetProperty("sceneRevision").GetUInt32();
                    if (revision != _scene + 1) throw new IOException("Unexpected scene revision.");
                    _scene = revision;
                    var talking = frame.GetProperty("talking").GetBoolean() && _armed && frame.GetProperty("outputGeneration").GetInt64() == _generation;
                    if (talking != _talking) robot.Log(talking ? "Mouth moves with the voice of the PC." : "Mouth stops.");
                    (_talking, _talkPose, _talkUntil) = (talking, frame.GetProperty("pose").GetString()!, Now + frame.GetProperty("holdMs").GetInt32());
                    var push = (frame.GetProperty("stickYaw").GetInt32() - 100, frame.GetProperty("stickPitch").GetInt32() - 100);
                    if (push != _stick) robot.Log($"Joystick {push.Item1:+0;-0;0} / {push.Item2:+0;-0;0}, mood {frame.GetProperty("mood").GetInt32()}.");
                    _stick = push;
                    robot._mood = frame.GetProperty("mood").GetInt32();
                    _stickUntil = push != (0, 0) && _armed && frame.GetProperty("outputGeneration").GetInt64() == _generation ? Now + 500 : 0;
                    var before = robot._face;
                    robot._face = $"{frame.GetProperty("style").GetString()} {frame.GetProperty("color").GetInt32():X6}{(talking ? $" {_talkPose} talking" : "")}";
                    if (robot._face != before) robot.Log($"Face: {robot._face}.");
                    break;
                case "device.reaction" or "device.expression":
                    var command = frame.GetProperty("command");
                    robot.LastReaction = command.GetProperty("correlationId").GetGuid();
                    Interlocked.Increment(ref robot._reactions);
                    robot.Log("Robot shows a face reaction.");
                    await Send("device.ack", new() { ["commandId"] = command.GetProperty("id").GetGuid(), ["correlationId"] = command.GetProperty("correlationId").GetGuid(),
                        ["outputGeneration"] = command.GetProperty("outputGeneration").GetInt64(), ["result"] = _armed ? "applied" : "rejected" });
                    break;
                default: throw new IOException("Unexpected gateway frame.");
            }
        }

        private async Task Control(JsonElement frame)
        {
            var generation = frame.GetProperty("outputGeneration").GetInt64();
            var armed = frame.GetProperty("armed").GetBoolean();
            var ends = !armed || generation != _generation;
            var reason = armed ? "generation" : "stop";
            (_armed, _generation, _muted) = (armed, generation, frame.GetProperty("muted").GetBoolean());
            var stopped = _capture;
            if (ends)
            {
                _grants.Clear();
                _talking = false;
                if (stopped is not null) stopped.Canceled = true;
            }
            else if (_muted) { _grants.Remove("motion"); _grants.Remove("idleMotion"); }
            await Send("device.ack", new() { ["controlSeq"] = frame.GetProperty("seq").GetUInt32(), ["controlRevision"] = frame.GetProperty("controlRevision").GetUInt32(),
                ["outputGeneration"] = generation, ["result"] = "applied" });
            robot.Log(armed ? "Robot armed. Nothing is enabled yet." : "Robot stopped and disarmed.");
            if (ends) await Cancel("canceled", reason);
            if (ends || _muted) await StopMove(ends ? reason : "muted");
        }

        private async Task Revoke(JsonElement frame)
        {
            var capability = frame.GetProperty("capability").GetString()!;
            var match = _grants.TryGetValue(capability, out var grant) && grant.Id == frame.GetProperty("grantId").GetGuid();
            if (match) _grants.Remove(capability);
            await Ack(frame, capability, _generation, "applied", null);
            if (!match) return;
            robot.Log($"{capability} disabled.");
            if (capability == "camera") await Cancel("canceled", "revoked");
            if (_move?.Permission == capability) await StopMove("revoked");
        }

        private void PlanLook() => _nextLook = Now + Random.Shared.Next(robot.IdleMinMs, robot.IdleMaxMs);

        // The head stays where it is. Nothing returns it to the center.
        private async Task StopMove(string reason)
        {
            if (_move is not { } move) return;
            _move = null;
            robot.Log($"Head move stopped: {reason}. Motors off.");
            await SendEnd(move.Command, "motion", 0, "canceled", reason);
        }

        private async Task Request(JsonElement frame)
        {
            var command = frame.GetProperty("command");
            var type = frame.GetProperty("type").GetString()!;
            var capability = type == "device.capture" ? "camera" : type == "device.motion" ? "motion" : command.GetProperty("capability").GetString()!;
            var id = command.GetProperty("id").GetGuid();
            var remaining = frame.GetProperty("remainingMs").GetInt32();
            var recover = type == "gateway.recover";
            var faulted = capability == "camera" && robot._cameraFault;
            string? reason = null;
            var result = "rejected";
            // Yes and no may also name the permission to look around.
            var permission = capability;
            if (type == "device.motion" && command.GetProperty("action").GetString() is "nod" or "shake" &&
                _grants.TryGetValue("idleMotion", out var idle) && idle.Id == command.GetProperty("grantId").GetGuid()) permission = "idleMotion";
            if (!_ids.Add(id)) result = "duplicate";
            else if (_ids.Count > 256) throw new IOException("Command ledger exhausted.");
            else if (capability is not ("headTouch" or "camera" or "motion" or "idleMotion")) reason = "unsupported";
            else if (faulted && !recover) reason = "faulted";
            else if (!_armed && !recover) reason = "disarmed";
            else if (command.GetProperty("outputGeneration").GetInt64() != _generation) reason = "staleGeneration";
            else if (frame.GetProperty("anchorSeq").GetUInt32() != _anchor) reason = "staleAnchor";
            else if (Now >= _anchorAt + remaining - 10) result = "expired";
            else if (_muted && !recover && capability is "motion" or "idleMotion") reason = "muted";
            else if (type is "device.capture" or "device.motion" && (!_grants.TryGetValue(permission, out var grant) || grant.Id != command.GetProperty("grantId").GetGuid())) reason = "disabled";
            else if (type == "device.capture" && _media is null) reason = "mediaUnavailable";
            else if (recover && !faulted) reason = "notFaulted";
            else if (capability == "camera" && (_capture is not null || robot._cameraLocked)) reason = "busy";
            else if (capability == "motion" && _move is not null) reason = "busy";
            else result = "applied";

            if (result == "applied" && type == "device.capture")
            {
                var view = command.GetProperty("profile").GetString() == "qvgaJpegView";
                robot.Log(view ? "Camera indicator on, live view." : "Camera indicator on, taking a photo.");
                _capture = new(command, robot.Use(SimulatedFault.SlowCamera), robot.Use(SimulatedFault.CameraFailure), robot.Use(SimulatedFault.Disconnect));
                _ = Prepare(_capture);
                return;
            }
            if (result == "applied" && type == "device.motion")
            {
                var action = command.GetProperty("action").GetString()!;
                robot.Log($"Head moves: {(command.TryGetProperty("direction", out var side) ? $"{action} {side.GetString()}" : action)}.");
                robot._gesture = action;
                _move = new(command, Now + 800, permission);
            }
            else if (result == "applied" && recover)
            {
                robot._cameraFault = false;
                robot.Log("Camera fault cleared. It stays disabled.");
            }
            else if (result == "applied")
            {
                var until = _anchorAt + command.GetProperty("durationMs").GetInt32() - (2000 - remaining) - 10;
                if (until <= Now) result = "expired";
                else
                {
                    _grants[capability] = (id, until);
                    robot.Log($"{capability} enabled.");
                    if (capability == "camera" && _media is null) _ = OpenMedia(id);
                    if (capability == "idleMotion") PlanLook();
                }
            }
            if (!recover && robot.Use(SimulatedFault.LostReply)) { robot.Log("Simulated: the reply was lost."); return; }
            await Ack(command, capability, _generation, result, reason);
        }

        private async Task Touch(int zone)
        {
            if (Now - _touchedAt < 2000) { robot.Log("Head touch ignored: at most one every two seconds."); return; }
            _touchedAt = Now;
            // Like the robot: petting counts without any permission, only the event needs one.
            (_pets, _petted) = (_pets + 1, _petted + 1);
            robot.Log($"Head touched, zone {zone}: {Feeling}.");
            if (!_grants.TryGetValue("headTouch", out var grant)) { return; }
            await Send("device.headTouch", new() { ["eventId"] = Guid.NewGuid(), ["grantId"] = grant.Id, ["zone"] = zone, ["heldMs"] = 180, ["uptimeMs"] = Now });
        }

        private async Task Prepare(Capture capture)
        {
            await Task.Delay(150, CancellationToken.None);
            Post(new CameraReady(capture));
        }

        private async Task Start(Capture capture)
        {
            if (robot.Use(SimulatedFault.CameraLocked))
            {
                (robot._cameraFault, robot._cameraLocked, _capture) = (true, true, null);
                _grants.Remove("camera");
                robot.Log("Simulated: the camera did not start. It stays locked until the simulator is restarted.");
                await Ack(capture.Command, "camera", capture.Command.GetProperty("outputGeneration").GetInt64(), "rejected", "faulted");
                await SendFault();
                return;
            }
            capture.Started = true;
            if (robot.Use(SimulatedFault.LostReply)) robot.Log("Simulated: the reply was lost.");
            else await Ack(capture.Command, "camera", _generation, "applied", null);
            _ = capture.View ? Stream(capture, _media!) : Transfer(capture, _media!, TestCard.Draw(robot._photos + 1));
        }

        private async Task Stream(Capture capture, ClientWebSocket media)
        {
            var chunk = new byte[4096];
            (chunk[0], chunk[1]) = (1, 4);
            capture.Command.GetProperty("id").GetGuid().TryWriteBytes(chunk.AsSpan(8), bigEndian: true, out _);
            var index = 0u;
            try
            {
                for (var number = 0; !capture.Canceled; number++)
                {
                    if (number == 10 && capture.Disconnect) { Post(new TransferEnded(capture, "disconnect")); return; }
                    if (number == 10 && capture.Fail) { Post(new TransferEnded(capture, "hardware")); return; }
                    var picture = TestCard.Live[number % TestCard.Live.Length];
                    for (var at = 0; at < picture.Length; at += 4072)
                    {
                        var length = Math.Min(4072, picture.Length - at);
                        BinaryPrimitives.WriteUInt32BigEndian(chunk.AsSpan(4), index++);
                        chunk[2] = at + length == picture.Length ? (byte)1 : (byte)0;
                        picture.AsSpan(at, length).CopyTo(chunk.AsSpan(24));
                        await media.SendAsync(chunk.AsMemory(0, 24 + length), WebSocketMessageType.Binary, true, _lifetime.Token);
                    }
                    await Task.Delay(capture.Slow ? 1000 : 120, _lifetime.Token);
                }
            }
            catch (Exception error) when (error is WebSocketException or IOException or OperationCanceledException or ObjectDisposedException) { Post(new MediaLost(media)); }
        }

        private async Task Transfer(Capture capture, ClientWebSocket media, byte[] pixels)
        {
            var chunk = new byte[4096];
            (chunk[0], chunk[1]) = (1, 1);
            capture.Command.GetProperty("id").GetGuid().TryWriteBytes(chunk.AsSpan(8), bigEndian: true, out _);
            try
            {
                for (var index = 0; capture.SentBytes < pixels.Length; index++)
                {
                    if (capture.Canceled) return;
                    if (index == 10 && capture.Disconnect) { Post(new TransferEnded(capture, "disconnect")); return; }
                    if (index == 10 && capture.Fail) { Post(new TransferEnded(capture, "hardware")); return; }
                    var length = Math.Min(4072, pixels.Length - capture.SentBytes);
                    BinaryPrimitives.WriteUInt32BigEndian(chunk.AsSpan(4), (uint)index);
                    chunk[2] = capture.SentBytes + length == pixels.Length ? (byte)1 : (byte)0;
                    pixels.AsSpan(capture.SentBytes, length).CopyTo(chunk.AsSpan(24));
                    await media.SendAsync(chunk.AsMemory(0, 24 + length), WebSocketMessageType.Binary, true, _lifetime.Token);
                    capture.SentBytes += length;
                    await Task.Delay(capture.Slow ? 180 : 10, _lifetime.Token);
                }
                Post(new TransferEnded(capture, "completed"));
            }
            catch (Exception error) when (error is WebSocketException or IOException or OperationCanceledException or ObjectDisposedException) { Post(new MediaLost(media)); }
        }

        private async Task Finish(Capture capture, string outcome)
        {
            if (outcome == "disconnect")
            {
                robot.Log("Simulated: the connection broke during the photo.");
                throw new IOException("Simulated disconnect.");
            }
            if (outcome == "hardware")
            {
                robot._cameraFault = true;
                _grants.Remove("camera");
                robot.Log("Simulated: the camera failed. Recover it before the next photo.");
                await Cancel("failed", "hardware");
                await SendFault();
                return;
            }
            _capture = null;
            robot._photos++;
            robot.Log("Photo sent, camera indicator off.");
            await SendEnd(capture.Command, "camera", capture.SentBytes, "completed", null);
        }

        private async Task Cancel(string result, string reason)
        {
            if (_capture is not { } capture) return;
            capture.Canceled = true;
            _capture = null;
            robot.Log($"{(capture.View ? "Live view" : "Photo")} ended: {reason}.");
            if (capture.Started) await SendEnd(capture.Command, "camera", capture.SentBytes, result, reason);
            else await Ack(capture.Command, "camera", capture.Command.GetProperty("outputGeneration").GetInt64(), "rejected",
                reason switch { "stop" => "disarmed", "generation" => "staleGeneration", "mediaLost" => "mediaUnavailable", _ => "disabled" });
        }

        private async Task OpenMedia(Guid grant)
        {
            var socket = Client(robot);
            try
            {
                using var budget = CancellationTokenSource.CreateLinkedTokenSource(_lifetime.Token);
                budget.CancelAfter(2000);
                await socket.ConnectAsync(Address("media"), budget.Token);
                var hello = new JsonObject { ["v"] = 1, ["type"] = "media.hello", ["seq"] = 1, ["sessionId"] = _id, ["deviceId"] = robot.Run.DeviceId,
                    ["bootId"] = robot._boot, ["grantId"] = grant, ["contractHash"] = GatewaySettings.CapabilityWireRevision };
                await Write(socket, hello);
                hello["type"] = "media.welcome";
                if (await Read(socket) is not { } welcome || !JsonNode.DeepEquals(JsonNode.Parse(welcome.GetRawText()), hello)) throw new IOException("Media refused.");
                Post(new MediaOpened(socket, grant));
                while (await Read(socket) is not null) { }
            }
            catch (Exception error) when (error is WebSocketException or IOException or OperationCanceledException or ObjectDisposedException) { }
            Post(new MediaLost(socket));
        }

        private static async Task CloseMedia(ClientWebSocket media)
        {
            using var budget = new CancellationTokenSource(500);
            try { await media.CloseOutputAsync(WebSocketCloseStatus.NormalClosure, "idle", budget.Token); }
            catch (Exception error) when (error is WebSocketException or IOException or OperationCanceledException or InvalidOperationException) { media.Abort(); }
        }

        private Task SendFault() => Send("device.fault", new() { ["faults"] = new JsonObject { ["camera"] = robot._cameraLocked ? "initFailed" : "hardware" }, ["uptimeMs"] = Now });

        private Task Ack(JsonElement command, string capability, long generation, string result, string? reason)
        {
            var fields = new JsonObject { ["commandId"] = command.GetProperty("id").GetGuid(), ["correlationId"] = command.GetProperty("correlationId").GetGuid(),
                ["capability"] = capability, ["outputGeneration"] = generation, ["result"] = result };
            if (reason is not null) fields["reason"] = reason;
            return Send("device.capabilityAck", fields);
        }

        private Task SendEnd(JsonElement command, string capability, int bytes, string result, string? reason)
        {
            var fields = new JsonObject { ["commandId"] = command.GetProperty("id").GetGuid(), ["correlationId"] = command.GetProperty("correlationId").GetGuid(),
                ["capability"] = capability, ["outputGeneration"] = command.GetProperty("outputGeneration").GetInt64(), ["result"] = result, ["mediaBytes"] = bytes };
            if (reason is not null) fields["reason"] = reason;
            return Send("device.capabilityEnd", fields);
        }

        private Task Send(string type, JsonObject fields)
        {
            var frame = new JsonObject { ["v"] = 1, ["type"] = type, ["seq"] = ++_seq, ["sessionId"] = _id };
            foreach (var (name, value) in fields) frame[name] = value?.DeepClone();
            return Write(_control, frame);
        }

        private async Task Write(ClientWebSocket socket, JsonNode frame) =>
            await socket.SendAsync(JsonSerializer.SerializeToUtf8Bytes(frame), WebSocketMessageType.Text, true, _lifetime.Token);

        private async Task<JsonElement?> Read(ClientWebSocket socket)
        {
            var buffer = new byte[4096];
            var used = 0;
            while (true)
            {
                var result = await socket.ReceiveAsync(buffer.AsMemory(used), _lifetime.Token);
                if (result.MessageType == WebSocketMessageType.Close) return null;
                if (result.MessageType != WebSocketMessageType.Text) throw new IOException("Unexpected gateway message.");
                used += result.Count;
                if (!result.EndOfMessage)
                {
                    if (used == buffer.Length) throw new IOException("Gateway message too large.");
                    continue;
                }
                using var json = JsonDocument.Parse(buffer.AsMemory(0, used));
                return json.RootElement.Clone();
            }
        }

        public async ValueTask DisposeAsync()
        {
            if (_capture is { } capture) capture.Canceled = true;
            await _lifetime.CancelAsync();
            _events.Writer.TryComplete();
            _media?.Dispose();
            _control.Dispose();
        }
    }

    private RunFolder Run => run;
    private void Log(string text) => log(text);
}
