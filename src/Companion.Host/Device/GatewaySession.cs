using System.Net.WebSockets;
using Companion.Application.Dialog;
using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

// A connection-scoped single writer. Operator requests are bounded latches, not
// queues. Only the existing application service can produce a ReactionCommand.
internal sealed class GatewaySession(WebSocket socket, DeviceIngress ingress, Guid sessionId,
    SimulationService simulation, TimeProvider clock, bool expressionsSupported, bool longExpressions = false,
    CapabilitySession? capabilities = null, SceneSession? scene = null)
{
    private static readonly TimeSpan Lease = TimeSpan.FromSeconds(6);
    private static readonly TimeSpan Window = TimeSpan.FromSeconds(2);
    private static readonly TimeSpan LongestFace = TimeSpan.FromSeconds(6);
    private readonly object _gate = new();
    private readonly HashSet<Guid> _touchIds = new(256);
    private bool _connected = true, _armRequested, _armed, _muted = true, _hasHeartbeat, _stopPending;
    private GatewayStop _stop = GatewayStop.None;
    private long _armGeneration, _heartbeatAt, _touchCount;
    private int? _heap, _psram;
    private string? _lastAck;
    private long? _greetingAt;
    private long _greetingGeneration;
    private uint _outSeq = 1, _controlRevision, _anchor;
    private long _uptime = -1, _lastTouchUptime = -1, _lcdReactionsApplied;
    private bool _pendingLcd;
    private int _commands;
    private Snapshot? _sent;
    private PendingControl? _pendingControl;
    private PendingDisplay? _pendingDisplay;
    private RequestedExpression? _expressionRequest;
    // The face of the newest reply, while the robot still shows the one before.
    private (string Pose, Guid Correlation, (long Epoch, long Generation) Permission, long At)? _nextReply;
    private GatewayExpressionStatus? _lastExpression;
    private bool _dialogExpressions;
    private long _dialogEpoch;
    private string _talkPose = "neutral"; // of the last reply
    private long? _displayStarted;
    private TimeSpan _displayWindow = Window;

    internal GatewayStatus Status()
    {
        lock (_gate) { return new(_connected, sessionId, _armed, _muted, _touchCount, _heap, _psram, _lastAck); }
    }

    internal (GatewayStatus Link, GatewayStop Stop) StopStatus()
    {
        lock (_gate) { return (Status(), _connected ? _stop : GatewayStop.None); }
    }

    internal GatewayPhysicalStatus PhysicalStatus()
    {
        lock (_gate) { return new(Status(), _lcdReactionsApplied, _connected && expressionsSupported,
            CanRequestExpression(simulation.GetState()), _connected ? _lastExpression : null, _connected && _dialogExpressions,
            _connected && scene is not null, _connected && scene?.Reported is { } r ? new(r.Pose, r.Source, r.Talking, r.Rest, r.Move, r.SceneRevision, r.Feeling, r.Pets) : null,
            _connected && scene is { Sticks: true }); }
    }

    internal CapabilitySession? Capabilities => capabilities;

    internal bool Wear(FaceLook look)
    {
        lock (_gate)
        {
            if (!_connected || scene is null) return false;
            scene.Wear(look);
            return true;
        }
    }

    // The voice of the PC. It belongs to the conversation faces, so their switch allows it.
    internal bool Talk(bool speaking)
    {
        lock (_gate)
        {
            if (!_connected || scene is null) return false;
            if (!speaking) { scene.Quiet(); return true; }
            var state = simulation.GetState();
            if (!_dialogExpressions || !_armed || state.IsMuted || state.IsStopped || state.OutputGeneration != _armGeneration) return false;
            scene.Talk(_talkPose);
            return true;
        }
    }

    // The joystick. The first push also asks for the motion permission, a push without one waits for nothing.
    internal bool Push(StickPush push)
    {
        lock (_gate)
        {
            if (!_connected || scene is not { Sticks: true }) return false;
            if (push == StickPush.Middle) { scene.Push(push); return true; }
            var link = Link();
            if (!link.Armed || link.Muted || capabilities?.AllowStick(link, _commands < 250) != true) return false;
            scene.Push(push);
            return true;
        }
    }

    internal CapabilityReply RequestCapability(CapabilityAction action, DeviceCapability capability, HeadMove move = HeadMove.Center)
    {
        lock (_gate)
        {
            if (capabilities is null) return new(false, "notSupported", null);
            // Leave room in the session ledger for the frames that reduce activity.
            return action != CapabilityAction.Disable && _commands >= 250
                ? new(false, "sessionLimit", null) : capabilities.Request(action, capability, Link(), move);
        }
    }

    internal CapabilityReply RequestView(bool on)
    {
        lock (_gate)
        {
            if (capabilities is null) return new(false, "notSupported", null);
            return on ? _commands >= 250 ? new(false, "sessionLimit", null) : capabilities.StartView(Link()) : capabilities.StopView();
        }
    }

    // Called with _gate held.
    private CapabilityLink Link()
    {
        var state = simulation.GetState();
        var ready = _connected && _hasHeartbeat && !_stopPending && _pendingControl is null &&
            _sent is { } sent && sent.Generation == state.OutputGeneration && clock.GetElapsedTime(_heartbeatAt) < Window;
        return new(_armed && _armRequested && !state.IsStopped && state.OutputGeneration == _armGeneration, ready,
            _sent?.Generation ?? 0, _anchor, _heartbeatAt, state.IsMuted, _commands < 240);
    }

    internal bool RequestArm()
    {
        lock (_gate)
        {
            var state = simulation.GetState();
            if (!_connected || !_hasHeartbeat || _stopPending || _pendingControl is not null ||
                clock.GetElapsedTime(_heartbeatAt) >= Lease || state.IsStopped)
                return false;
            _armGeneration = state.OutputGeneration;
            _armRequested = true;
            capabilities?.WantLookAround();
            _stop = GatewayStop.None;
            return true;
        }
    }

    internal bool RequestStop()
    {
        lock (_gate)
        {
            if (!_connected) return false;
            BeginStop();
            return true;
        }
    }

    internal bool RequestGreeting()
    {
        lock (_gate)
        {
            var state = simulation.GetState();
            if (!_connected || !_armed || !_armRequested || state.IsStopped ||
                state.OutputGeneration != _armGeneration || _greetingAt.HasValue || _expressionRequest is not null ||
                (_displayStarted is { } started && clock.GetElapsedTime(started) < _displayWindow)) return false;
            _greetingAt = clock.GetTimestamp();
            _greetingGeneration = state.OutputGeneration;
            return true;
        }
    }

    internal bool SetDialogExpressions(bool enabled)
    {
        lock (_gate)
        {
            var state = simulation.GetState();
            if (enabled && (state.IsMuted || !CanRequestExpression(state))) return false;
            if (_dialogExpressions != enabled) _dialogEpoch++;
            _dialogExpressions = enabled;
            if (!enabled && _expressionRequest is { Dialog: true }) CancelExpression("canceled");
            return true;
        }
    }

    internal (long Epoch, long Generation)? CaptureDialogPermission()
    {
        lock (_gate)
        {
            var state = simulation.GetState();
            return _dialogExpressions && CanExpress(state) ? (_dialogEpoch, state.OutputGeneration) : null;
        }
    }

    internal bool RequestDialogExpression(DialogResult result, (long Epoch, long Generation) permission)
    {
        lock (_gate)
        {
            var pose = DialogExpressionPolicy.SelectPose(result);
            if (!_dialogExpressions || permission.Epoch != _dialogEpoch || pose is null ||
                simulation.GetState().OutputGeneration != permission.Generation)
                return false;
            _talkPose = pose;
            // A plain yes or no is also said with the head. A refusal only means no gesture.
            if (scene is not null && DialogGesturePolicy.Select(result) is { } yes)
                RequestCapability(CapabilityAction.Move, DeviceCapability.Motion, yes ? HeadMove.Nod : HeadMove.Shake);
            _nextReply = (pose, result.CorrelationId, permission, clock.GetTimestamp());
            ShowReply();
            return _expressionRequest is not null || _nextReply is not null;
        }
    }

    // Called with _gate held. Only the newest reply waits, and only as long as one face lasts.
    private void ShowReply()
    {
        if (_nextReply is not { } next) return;
        var state = simulation.GetState();
        if (!_dialogExpressions || next.Permission != (_dialogEpoch, state.OutputGeneration) || !CanExpress(state) ||
            clock.GetElapsedTime(next.At) >= LongestFace) { _nextReply = null; return; }
        if (!CanRequestExpression(state)) return;
        _nextReply = null;
        if (RequestExpression(next.Pose, next.Correlation) && _expressionRequest is { } request)
            _expressionRequest = request with { Dialog = true };
    }

    internal bool RequestExpression(string pose, Guid? correlationId = null)
    {
        lock (_gate)
        {
            var state = simulation.GetState();
            if (!ExpressionExchange.IsPose(pose) || !CanRequestExpression(state)) return false;
            if (scene is not { Feels: true }) pose = pose switch { "crying" => "sad", "offended" => "skeptical", _ => pose };
            _expressionRequest = new(new ExpressionCommand(Guid.NewGuid(), correlationId ?? Guid.NewGuid(), clock.GetUtcNow(), state.OutputGeneration, pose) { TtlMs = longExpressions ? 5000 : 2000 },
                clock.GetTimestamp());
            _lastExpression = new(pose, "awaitingAck");
            return true;
        }
    }

    // Only evaluated under _gate. No latch may wait behind another display, except the newest reply.
    private bool CanRequestExpression(PetState state) => CanExpress(state) &&
        _expressionRequest is null && !_greetingAt.HasValue && !_displayStarted.HasValue;

    private bool CanExpress(PetState state) => expressionsSupported && _connected && _armed &&
        _armRequested && !_stopPending && _hasHeartbeat && _pendingControl is null &&
        !state.IsStopped && state.OutputGeneration == _armGeneration && clock.GetElapsedTime(_heartbeatAt) < Window;

    internal void Disconnect()
    {
        lock (_gate) { _connected = false; Disarm(); _muted = true; capabilities?.Close(); }
    }

    // Called with _gate held. Every Stop goes through here, whoever asked for it.
    private void BeginStop()
    {
        _stopPending = true;
        _stop = GatewayStop.Pending;
        Disarm();
    }

    // Called with _gate held, once the robot has acknowledged the disarmed control.
    private void ConfirmStop()
    {
        _stopPending = false;
        if (_stop == GatewayStop.Pending) _stop = GatewayStop.Confirmed;
    }

    // Called with _gate held.
    private void Disarm()
    {
        _armRequested = false; _armed = false; _greetingAt = null; _dialogExpressions = false; _dialogEpoch++;
        CancelExpression("canceled");
        capabilities?.Cancel();
        scene?.Quiet();
    }

    private void CancelExpression(string result)
    {
        _expressionRequest = null;
        if (_lastExpression is { Result: "awaitingAck" } waiting)
            _lastExpression = waiting with { Result = result };
    }

    internal async Task RunAsync(CancellationToken token)
    {
        using var lifetime = CancellationTokenSource.CreateLinkedTokenSource(token);
        var began = clock.GetTimestamp();
        Task<DeviceInbound?>? receive = null;
        try
        {
            receive = GatewayWire.Receive(socket, lifetime.Token, capabilities is not null);
            while (!lifetime.IsCancellationRequested)
            {
                // Recheck local safety before handling ordinary inbound events/output.
                CheckDeadlines(began);
                await SynchronizeControl(lifetime.Token);
                await TryCapability(lifetime.Token);
                await TryScene(lifetime.Token);
                if (receive.IsCompleted)
                {
                    var message = await receive;
                    if (message is null) break;
                    if (!ingress.Admit(message)) throw new DeviceProtocolException(WebSocketCloseStatus.ProtocolError);
                    await Handle(message, lifetime.Token);
                    receive = GatewayWire.Receive(socket, lifetime.Token, capabilities is not null);
                    continue;
                }
                await TryExpression(lifetime.Token);
                await TryGreeting(lifetime.Token);
                await Task.WhenAny(receive, Task.Delay(TimeSpan.FromMilliseconds(20), lifetime.Token));
            }
            await TryClose(WebSocketCloseStatus.NormalClosure);
        }
        catch (DeviceProtocolException error) { await TryClose(error.Code); }
        catch (Exception error) when (error is OperationCanceledException or WebSocketException or IOException)
        { /* socket failure is a disconnect, never replay */ }
        finally
        {
            Disconnect(); ingress.Close(); lifetime.Cancel();
            if (receive is not null)
            {
                if (!receive.IsCompleted) socket.Abort();
                try { await receive; }
                catch (Exception error) when (error is OperationCanceledException or WebSocketException or IOException or DeviceProtocolException) { }
            }
        }
    }

    private async Task TryClose(WebSocketCloseStatus code)
    {
        Disconnect();
        using var budget = new CancellationTokenSource(TimeSpan.FromMilliseconds(500));
        try { await socket.CloseOutputAsync(code, "Device session closed", budget.Token); }
        catch (Exception error) when (error is OperationCanceledException or WebSocketException or InvalidOperationException) { }
    }

    private void CheckDeadlines(long began)
    {
        lock (_gate)
        {
            if (clock.GetElapsedTime(_hasHeartbeat ? _heartbeatAt : began) >= Lease ||
                (_pendingControl is { } control && clock.GetElapsedTime(control.SentAt) >= Window))
                throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
            if (capabilities?.CheckDeadlines() == true) BeginStop();
            if (_expressionRequest is { } request && clock.GetElapsedTime(request.RequestedAt) >= Window)
                CancelExpression("expired");
            if (_displayStarted is { } started && clock.GetElapsedTime(started) >= Window &&
                _pendingDisplay is { Pose: not null })
            { CancelExpression("expired"); _pendingDisplay = null; }
            if (_displayStarted is { } displayStart && clock.GetElapsedTime(displayStart) >= _displayWindow)
            {
                _displayStarted = null; _pendingDisplay = null; _pendingLcd = false;
            }
        }
    }

    private uint NextSequence()
    {
        if (_outSeq == uint.MaxValue) throw new DeviceProtocolException(WebSocketCloseStatus.ProtocolError);
        return ++_outSeq;
    }

    private async Task SynchronizeControl(CancellationToken token)
    {
        Snapshot desired;
        PendingControl pending;
        lock (_gate)
        {
            var state = simulation.GetState();
            if ((_sent is { Armed: true } previousArm && previousArm.Generation != state.OutputGeneration) ||
                (_armRequested && (state.IsStopped || _armGeneration != state.OutputGeneration)))
                BeginStop();
            var arm = _armRequested && !_stopPending && _hasHeartbeat && !state.IsStopped;
            // New sessions are disarmed/muted until explicit owner arm.
            desired = new(arm, !arm || state.IsMuted, state.OutputGeneration);
            if (_sent == desired)
            {
                if (!desired.Armed && _pendingControl is null) ConfirmStop();
                return;
            }
            if (!_hasHeartbeat && _sent is null) return;
            if (state.OutputGeneration is < 0 or > DisplayExchange.MaxGeneration ||
                (_sent is { } ordered && state.OutputGeneration < ordered.Generation) || _controlRevision == uint.MaxValue)
                throw new DeviceProtocolException(WebSocketCloseStatus.ProtocolError);
            if (_sent is { } previous && (previous.Generation != desired.Generation || !arm))
            { _pendingDisplay = null; _pendingLcd = false; _displayStarted = null; _greetingAt = null; CancelExpression("canceled"); }
            if (desired is { Armed: true, Muted: true }) capabilities?.Mute();
            _armed = false; _muted = true; // wait for application ACK even if arm was requested
            _sent = desired;
            pending = new(NextSequence(), ++_controlRevision, desired, clock.GetTimestamp());
            _pendingControl = pending;
        }
        await GatewayWire.Send(socket, new { v = 1, type = "gateway.control", seq = pending.Seq, sessionId,
            controlRevision = pending.Revision, outputGeneration = desired.Generation,
            armed = desired.Armed, stopped = !desired.Armed, muted = desired.Muted }, token);
    }

    private async Task Handle(DeviceInbound message, CancellationToken token)
    {
        switch (message)
        {
            case DeviceHeartbeat hb:
                if (hb.UptimeMs < _uptime) throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
                _uptime = hb.UptimeMs;
                // Echo before publishing this anchor to the writer/owner.
                var stamp = clock.GetTimestamp();
                await GatewayWire.Send(socket, new { v = 1, type = "gateway.heartbeat", seq = NextSequence(), sessionId,
                    anchorSeq = hb.Seq }, token);
                lock (_gate)
                {
                    _hasHeartbeat = true; _heartbeatAt = stamp; _anchor = hb.Seq;
                    _heap = hb.FreeHeap; _psram = hb.FreePsram;
                    capabilities?.LookAround(Link());
                }
                break;
            case DeviceTouch touch:
                await ReactToTouch(touch.EventId, touch.UptimeMs, PetEventKind.LcdTap, null, token);
                break;
            case DeviceHeadTouch touch when capabilities is not null:
                await ReactToTouch(touch.EventId, touch.UptimeMs, BehaviorReducer.ClassifyHeadTouch(TimeSpan.FromMilliseconds(touch.HeldMs)), touch, token);
                break;
            case DeviceCapabilityAck ack when capabilities is not null:
                capabilities.Acknowledge(ack);
                break;
            case DeviceCapabilityEnd end when capabilities is not null:
                capabilities.End(end);
                break;
            case DeviceFault fault when capabilities is not null:
                capabilities.SetFaults(fault);
                break;
            case DeviceState state when scene is not null:
                lock (_gate)
                {
                    var known = scene.Reported?.Pets ?? state.Pets;
                    scene.Reported = state;
                    // Nice petting lifts the mood, too much of it lowers it. A Stop leaves the mood alone.
                    var kind = state.Feeling is "pleased" or "enough" ? PetEventKind.Petted : PetEventKind.Pestered;
                    for (var count = Math.Min(state.Pets > known ? state.Pets - known : 0, 3); count > 0; count--)
                        simulation.Process(new(Guid.NewGuid(), Guid.NewGuid(), clock.GetUtcNow(), kind), token);
                }
                break;
            case DeviceControlAck ack:
                lock (_gate)
                {
                    if (_pendingControl is not { } expected || ack.ControlSeq != expected.Seq ||
                        ack.ControlRevision != expected.Revision || ack.OutputGeneration != expected.State.Generation) return;
                    if (ack.Result != "applied") throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
                    var state = simulation.GetState();
                    _armed = _armRequested && expected.State.Armed && !state.IsStopped &&
                        state.OutputGeneration == expected.State.Generation;
                    _muted = !_armed || expected.State.Muted || state.IsMuted;
                    if (!expected.State.Armed) { ConfirmStop(); capabilities?.StopAcknowledged(); }
                    _pendingControl = null;
                }
                break;
            case DeviceDisplayAck display:
                lock (_gate)
                {
                    var state = simulation.GetState();
                    if (_armed && _armRequested && !_stopPending && !state.IsStopped &&
                        _pendingDisplay is { } frame && state.OutputGeneration == frame.Generation && _displayStarted is { } started &&
                        clock.GetElapsedTime(started) < Window &&
                        DisplayExchange.Matches(sessionId, frame.Id, frame.CorrelationId, frame.Generation, display.Ack))
                    {
                        _lastAck = display.Ack.Result;
                        if (_pendingLcd && display.Ack.Result == "applied") _lcdReactionsApplied++;
                        if (frame.Pose is { } pose) _lastExpression = new(pose, display.Ack.Result);
                        _pendingDisplay = null; _pendingLcd = false;
                    }
                }
                break;
            default: throw new DeviceProtocolException(WebSocketCloseStatus.ProtocolError);
        }
    }

    private async Task TryCapability(CancellationToken token)
    {
        object? frame;
        lock (_gate)
        {
            frame = capabilities?.Next(Link(), _outSeq + 1);
            if (frame is null) return;
            if (_commands >= 256 || _outSeq == uint.MaxValue)
                throw new DeviceProtocolException(WebSocketCloseStatus.ProtocolError);
            _outSeq++; _commands++;
        }
        await GatewayWire.Send(socket, frame, token);
    }

    private async Task TryScene(CancellationToken token)
    {
        SceneFrame? frame;
        lock (_gate)
        {
            if (scene is null || !_hasHeartbeat || _sent is not { } sent) return;
            frame = scene.Next(_outSeq + 1, sent.Generation, simulation.GetState().Mood);
            if (frame is null) return;
            NextSequence();
        }
        await GatewayWire.Send(socket, frame, token);
    }

    private async Task TryExpression(CancellationToken token)
    {
        ExpressionFrame? frame;
        lock (_gate)
        {
            ShowReply();
            if (_expressionRequest is not { } requested) return;
            _expressionRequest = null; // consume once; never retry
            var state = simulation.GetState();
            var elapsed = clock.GetElapsedTime(requested.RequestedAt);
            if (!CanRequestExpression(state) || _sent is not { Armed: true } current ||
                current.Generation != state.OutputGeneration || current.Muted != state.IsMuted)
            { CancelExpression("canceled"); return; }
            if (_commands >= 256 || _outSeq == uint.MaxValue)
                throw new DeviceProtocolException(WebSocketCloseStatus.ProtocolError);
            frame = ExpressionExchange.Prepare(requested.Command, state, clock.GetUtcNow(), elapsed,
                sessionId, _outSeq + 1, _anchor, expressionsSupported, true);
            if (frame is null) { CancelExpression("expired"); return; }
            var command = frame.Command;
            _outSeq++; _commands++; _displayStarted = requested.RequestedAt; _displayWindow = TimeSpan.FromMilliseconds(command.TtlMs);
            _pendingDisplay = new(command.Id, command.CorrelationId, command.OutputGeneration, command.Pose);
            _pendingLcd = false; _lastAck = null;
        }
        await SendOutput(frame, frame.Command.OutputGeneration, frame.Command.IssuedAt, token);
    }

    private async Task TryGreeting(CancellationToken token)
    {
        DisplayFrame? frame;
        lock (_gate)
        {
            if (_greetingAt is not { } requested) return;
            _greetingAt = null; // no retry, queue or stale replay
            frame = PrepareReaction(new(Guid.NewGuid(), Guid.NewGuid(), clock.GetUtcNow(), PetEventKind.DesktopLogin),
                _greetingGeneration, requested, true, token);
        }
        if (frame is not null) await SendReaction(frame, token);
    }

    // LCD and head touches share the ledger and the reaction policy, not the counters.
    private async Task ReactToTouch(Guid eventId, long uptimeMs, PetEventKind kind, DeviceHeadTouch? head, CancellationToken token)
    {
        DisplayFrame? frame;
        lock (_gate)
        {
            if (_touchIds.Contains(eventId)) return;
            if (_touchIds.Count >= 256) throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
            _touchIds.Add(eventId);
            if (head is null) _touchCount++;
            else if (!capabilities!.Touch(head)) return;
            else if (scene is { Feels: true }) return; // its report says how it felt

            // A touch belongs to the current heartbeat interval, not a future
            // arm or a previous session. Count suppressed taps as telemetry.
            var fresh = _uptime >= 0 && uptimeMs >= _uptime &&
                uptimeMs - _uptime < 2000 && uptimeMs >= _lastTouchUptime;
            if (fresh) _lastTouchUptime = uptimeMs;
            frame = PrepareReaction(new(eventId, eventId, clock.GetUtcNow(), kind, head?.Zone),
                _armGeneration, clock.GetTimestamp(), fresh && !_greetingAt.HasValue && _expressionRequest is null, token);
        }
        if (frame is not null) await SendReaction(frame, token);
    }

    // Called with _gate held by the single connection writer.
    private DisplayFrame? PrepareReaction(SimulationEvent input, long generation, long requested,
        bool eligible, CancellationToken token)
    {
        var state = simulation.GetState();
        var allowed = eligible && _connected && _armed && _armRequested && !_stopPending && _hasHeartbeat &&
            _pendingControl is null && !state.IsStopped && state.OutputGeneration == generation &&
            state.OutputGeneration == _armGeneration && clock.GetElapsedTime(_heartbeatAt) < Window &&
            clock.GetElapsedTime(requested) < Window && !_displayStarted.HasValue;
        if (!allowed)
        {
            if (input.Kind is PetEventKind.LcdTap or PetEventKind.HeadTouch or PetEventKind.HeadTap)
                simulation.Process(input, token, expectedGeneration: generation, expired: true);
            return null;
        }
        if (_commands >= 256 || _outSeq == uint.MaxValue) throw new DeviceProtocolException(WebSocketCloseStatus.ProtocolError);
        var issueStamp = clock.GetTimestamp();
        var result = simulation.Process(input, token, expectedGeneration: generation);
        if (result.Command is not { } command) return null;
        // The robot shows its own face for a head touch at once and can tell a
        // stroke from a resting finger. The Host only updates the mood.
        if (input.Kind is PetEventKind.HeadTouch or PetEventKind.HeadTap) return null;
        state = simulation.GetState();
        if (_sent is not { } current || state.OutputGeneration != current.Generation || state.IsMuted != current.Muted ||
            !current.Armed || state.IsStopped) return null;
        var frame = DisplayExchange.Prepare(command, state, clock.GetUtcNow(), clock.GetElapsedTime(issueStamp),
            sessionId, _outSeq + 1, _anchor, true, true);
        if (frame is null) return null;
        _outSeq++; _commands++; _displayStarted = issueStamp; _displayWindow = Window; _pendingDisplay = new(command.Id, command.CorrelationId, command.OutputGeneration, null); _lastAck = null;
        _pendingLcd = input.Kind == PetEventKind.LcdTap;
        return frame;
    }

    private Task SendReaction(DisplayFrame frame, CancellationToken token) =>
        SendOutput(frame, frame.Command.OutputGeneration, frame.Command.IssuedAt, token);

    private async Task SendOutput(object frame, long generation, DateTimeOffset issuedAt, CancellationToken token)
    {
        // Final policy check at dispatch. If the sequence was reserved and policy
        // changed, close rather than leaving a gap or sending stale output.
        lock (_gate)
        {
            var state = simulation.GetState();
            var age = clock.GetUtcNow() - issuedAt;
            if (!_armed || !_armRequested || _stopPending || !ActionArbiter.Allows(state, ActionResource.Display) ||
                state.OutputGeneration != generation ||
                _sent is not { Armed: true } current || state.IsMuted != current.Muted || current.Generation != generation ||
                clock.GetElapsedTime(_heartbeatAt) >= Window ||
                age < TimeSpan.Zero || age >= Window || _displayStarted is not { } started ||
                clock.GetElapsedTime(started) >= Window)
                throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
        }
        await GatewayWire.Send(socket, frame, token);
    }

    private sealed record PendingDisplay(Guid Id, Guid CorrelationId, long Generation, string? Pose);
    private sealed record RequestedExpression(ExpressionCommand Command, long RequestedAt, bool Dialog = false);
    private sealed record Snapshot(bool Armed, bool Muted, long Generation);
    private sealed record PendingControl(uint Seq, uint Revision, Snapshot State, long SentAt);
}
