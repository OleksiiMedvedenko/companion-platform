using System.Net.WebSockets;
using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

internal enum CapabilityAction { Enable, Disable, Recover, Capture, Move, View }

// What the control session knows at the moment of a request or a send.
internal sealed record CapabilityLink(bool Armed, bool Ready, long Generation, uint Anchor, long AnchorAt, bool Muted = false, bool Room = true);
internal sealed record CapabilityReply(bool Accepted, string? Reason, Guid? RequestId);

public sealed record CapabilityOutcome(Guid Id, string Action, string Result, string? Reason);
public sealed record CapabilityState(string Name, bool Advertised, bool Implemented, string State, int? SecondsLeft,
    bool Busy, string? Fault, CapabilityOutcome? LastResult);
public sealed record HeadTouchState(long Count, int? LastZone, int? LastHeldMs);
// View: unsupported, off, starting or on. ViewReason: why the last one ended by itself.
public sealed record CameraState(bool MediaConnected, Guid? SnapshotId, int? SnapshotSecondsLeft, string View = "unsupported", string? ViewReason = null);

internal enum MediaBinding { Rejected, Wait, Ready }

// The gateway owns the socket. The session only cancels it.
internal sealed class MediaConnection(CancellationTokenSource lifetime)
{
    internal MediaReceiver Receiver { get; } = new();
    internal void Close() => _ = lifetime.CancelAsync();
}

// Grants, faults and the camera and motion operations of one control session. Frames
// leave only through the control writer; the media reader only delivers chunks.
internal sealed class CapabilitySession(DeviceHello hello, Guid sessionId, TimeProvider clock)
{
    internal static readonly TimeSpan Window = TimeSpan.FromSeconds(2);
    // The camera bound is TBD in the contract. Ten seconds is a provisional Host limit.
    internal static readonly TimeSpan CaptureLimit = TimeSpan.FromSeconds(10) + Window;
    // Provisional as well. Every named move is planned to take less than three seconds.
    internal static readonly TimeSpan MoveLimit = TimeSpan.FromSeconds(5) + Window;
    internal static readonly TimeSpan SnapshotLifetime = TimeSpan.FromSeconds(60);
    private static readonly TimeSpan MediaIdle = TimeSpan.FromSeconds(5);
    // Nobody looks: the page is closed or hidden.
    internal static readonly TimeSpan ViewIdle = TimeSpan.FromSeconds(5);
    private const int ViewTries = 6;
    private readonly object _gate = new();
    private readonly Slot[] _slots = [.. Enum.GetValues<DeviceCapability>().Select(c => new Slot(c, hello.Advertised.Contains(c)))];
    private MediaConnection? _media;
    private long? _mediaIdleAt, _stickAskedAt;
    private Snapshot? _snapshot;
    private bool _closed, _stopping, _stopRequired, _lookAround;
    private int _lookAroundTries;
    private long _headTouches;
    private int? _lastZone, _lastHeldMs;

    // A live view is a wish: the grant and the command follow from it, again after every grant.
    private long? _viewReadAt, _viewWaitsAt;
    private int _viewTries;
    private uint _pictures;
    private byte[]? _picture;
    private string? _viewReason;

    private bool HasView => GatewaySettings.HasView(hello.ContractHash) && Camera.Advertised;
    private Slot Camera => _slots[(int)DeviceCapability.Camera];

    // Reached only from the authenticated operator API. The only other grant is LookAround.
    internal CapabilityReply Request(CapabilityAction action, DeviceCapability capability, CapabilityLink link, HeadMove move = HeadMove.Center)
    {
        lock (_gate)
        {
            var slot = _slots[(int)capability];
            // Off stays off until the owner arms again or turns it on.
            if (capability == DeviceCapability.IdleMotion && action == CapabilityAction.Disable) _lookAround = false;
            if (Refusal(action, slot, link, move) is { } reason) return new(false, reason, null);
            if (capability == DeviceCapability.IdleMotion && action == CapabilityAction.Enable) WantLookAround();
            if (action == CapabilityAction.Disable)
            {
                if (slot == Camera) ForgetView(null);
                return new(true, null, Disable(slot));
            }
            if (action == CapabilityAction.Capture) _snapshot = null;
            return new(true, null, Queue(slot, action, link, move));
        }
    }

    internal CapabilityReply StartView(CapabilityLink link)
    {
        lock (_gate)
        {
            if (!HasView) return new(false, "notSupported", null);
            if (_viewReadAt is null)
            {
                if (IsBusy(Camera)) return new(false, "busy", null);
                if (Camera.Grant is null && Refusal(CapabilityAction.Enable, Camera, link) is { } reason) return new(false, reason, null);
                if (!link.Armed) return new(false, "disarmed", null);
                ForgetView(null);
            }
            _viewReadAt = clock.GetTimestamp();
            return new(true, null, Guid.NewGuid());
        }
    }

    internal CapabilityReply StopView()
    {
        lock (_gate)
        {
            if (_viewReadAt is null) return new(false, "off", null);
            EndView(null);
            return new(true, null, Guid.NewGuid());
        }
    }

    // The newest picture after `after`. Reading keeps the view alive. Null without a view.
    internal (uint Number, byte[]? Jpeg)? Picture(uint after)
    {
        lock (_gate)
        {
            if (_viewReadAt is null) return null;
            _viewReadAt = clock.GetTimestamp();
            return (_pictures, _pictures != after ? _picture : null);
        }
    }

    private void ForgetView(string? reason)
    {
        _viewReadAt = _viewWaitsAt = null;
        _viewTries = 0;
        _picture = null;
        _viewReason = reason;
    }

    private void EndView(string? reason)
    {
        ForgetView(reason);
        // A photo that was asked for in the meantime keeps its grant.
        if (Camera.Operation is { Request.Action: CapabilityAction.Capture } || Camera.Pending is { Action: CapabilityAction.Capture }) return;
        if (Camera.Grant is not null || Camera.Pending is { Action: CapabilityAction.Enable or CapabilityAction.View }) Disable(Camera);
    }

    // The next step towards the wished view. Called before every frame.
    private void FollowView(CapabilityLink link)
    {
        if (_viewReadAt is not { } read) return;
        if (clock.GetElapsedTime(read) >= ViewIdle) { EndView("notWatched"); return; }
        var slot = Camera;
        if (slot.Fault is not null) { ForgetView("faulted"); return; }
        if (!link.Armed) { EndView("disarmed"); return; }
        if (IsBusy(slot) || slot.Pending is not null || slot.Revoke is not null || slot.Uncertain || !link.Ready) return;
        var action = slot.Grant is null ? CapabilityAction.Enable : CapabilityAction.View;
        // The connection of the last grant closes first: its end would take the new grant with it.
        if (action == CapabilityAction.Enable && _media is not null) return;
        if (action == CapabilityAction.View && _media is null)
        {
            _viewWaitsAt ??= clock.GetTimestamp();
            if (clock.GetElapsedTime(_viewWaitsAt.Value) >= CaptureLimit) EndView("mediaUnavailable");
            return;
        }
        _viewWaitsAt = null;
        if (!link.Room) { EndView("sessionLimit"); return; }
        if (++_viewTries > ViewTries) { EndView(slot.Last?.Reason ?? "failed"); return; }
        Queue(slot, action, link);
    }

    private Guid Queue(Slot slot, CapabilityAction action, CapabilityLink link, HeadMove move = HeadMove.Center)
    {
        var request = new PendingRequest(Guid.NewGuid(), Guid.NewGuid(), action, clock.GetUtcNow(), clock.GetTimestamp(), link.Generation)
        { Move = move, GrantMs = slot == Camera && _viewReadAt is not null ? CapabilityExchange.ViewGrantMs : CapabilityExchange.GrantMs(slot.Capability) };
        slot.Pending = request;
        slot.Last = new(request.Id, Name(action), "pending", null);
        return request.Id;
    }

    // Looking around belongs to an armed robot like blinking, so the owner's arm
    // allows it too. Renewed until Stop, a fault or the owner's switch ends it.
    internal void WantLookAround() { lock (_gate) { _lookAround = true; _lookAroundTries = 0; } }

    // Called with every heartbeat.
    internal void LookAround(CapabilityLink link)
    {
        lock (_gate)
        {
            var slot = _slots[(int)DeviceCapability.IdleMotion];
            if (slot.Grant is not null) _lookAroundTries = 0;
            if (!_lookAround || _lookAroundTries >= 3 || Refusal(CapabilityAction.Enable, slot, link) is not null) return;
            _lookAroundTries++;
            Queue(slot, CapabilityAction.Enable, link);
        }
    }

    // True while named motion is allowed, or on its way. A refused grant is not asked for again at once.
    internal bool AllowStick(CapabilityLink link, bool mayAsk)
    {
        lock (_gate)
        {
            var slot = _slots[(int)DeviceCapability.Motion];
            if (slot.Grant is not null) return slot.Revoke is null && slot.Fault is null;
            if (slot.Pending is { Action: CapabilityAction.Enable }) return true;
            if (!mayAsk || (_stickAskedAt is { } asked && clock.GetElapsedTime(asked) < Window) ||
                Refusal(CapabilityAction.Enable, slot, link) is not null) return false;
            _stickAskedAt = clock.GetTimestamp();
            Queue(slot, CapabilityAction.Enable, link);
            return true;
        }
    }

    private string? Refusal(CapabilityAction action, Slot slot, CapabilityLink link, HeadMove move = HeadMove.Center)
    {
        if (_closed) return "notConnected";
        if (!slot.Advertised) return "notAdvertised";
        if (!CapabilityExchange.IsImplemented(slot.Capability)) return "notImplemented";
        if (action == CapabilityAction.Disable)
            return slot.Grant is null && slot.Pending is null && slot.Revoke is null ? "off" : null;
        if (action != CapabilityAction.Recover && !link.Armed) return "disarmed";
        if (action != CapabilityAction.Recover && link.Muted && CapabilityExchange.EndsOnMute(slot.Capability)) return "muted";
        if (!link.Ready) return "notReady";
        if (slot.Uncertain) return "uncertain";
        if (slot.Pending is not null || slot.Revoke is not null) return "pending";
        if (action == CapabilityAction.Recover) return slot.Fault is null ? "notFaulted" : IsBusy(slot) ? "busy" : null;
        if (slot.Fault is not null) return "faulted";
        if (IsBusy(slot)) return "busy";
        if (action == CapabilityAction.Enable) return slot.Grant is null ? null : "alreadyOn";
        return Permit(slot, action, move) is null ? "off" : action == CapabilityAction.Capture && _media is null ? "mediaUnavailable" : null;
    }

    // The permission that an operation names.
    private Grant? Permit(Slot slot, CapabilityAction action, HeadMove move)
    {
        if (slot.Grant is not null || action != CapabilityAction.Move || !CapabilityExchange.IsGesture(move)) return slot.Grant;
        var idle = _slots[(int)DeviceCapability.IdleMotion];
        return idle.Revoke is null && !idle.Uncertain ? idle.Grant : null;
    }

    private void Forget(Guid grantId)
    {
        foreach (var slot in _slots) if (slot.Grant?.Id == grantId) slot.Grant = null;
    }

    // Reducing activity needs no arm. An unsent request disappears without a frame.
    private Guid Disable(Slot slot)
    {
        if (slot.Revoke is { } running) return running.Id;
        var pending = slot.Pending;
        slot.Pending = null;
        pending?.Stream?.End();
        VoidOperation(slot);
        if (slot.Grant is null && pending is { SentAt: null })
        {
            slot.Last = new(pending.Id, "disable", "applied", null);
            return pending.Id;
        }
        slot.Uncertain = pending is { SentAt: not null };
        var revoke = new Revocation(Guid.NewGuid(), Guid.NewGuid(), slot.Grant?.Id ?? pending!.Id, true);
        slot.Revoke = revoke;
        slot.Last = new(revoke.Id, "disable", "pending", null);
        return revoke.Id;
    }

    // The next control frame, or null. Called by the single writer, which sends it at once.
    internal object? Next(CapabilityLink link, uint seq)
    {
        lock (_gate)
        {
            if (_closed) return null;
            FollowView(link);
            foreach (var slot in _slots)
            {
                if (slot.Revoke is not { SentAt: null } revoke) continue;
                revoke.SentAt = clock.GetTimestamp();
                revoke.Generation = link.Generation;
                return new RevokeFrame(sessionId, seq, revoke.Id, revoke.CorrelationId, slot.Capability, revoke.GrantId);
            }
            foreach (var slot in _slots)
            {
                if (slot.Pending is not { SentAt: null } request) continue;
                var capture = request.Action is CapabilityAction.Capture or CapabilityAction.View;
                if (!link.Ready || link.Generation != request.Generation ||
                    (request.Action != CapabilityAction.Recover && !link.Armed) ||
                    (IsOperation(request.Action) && Permit(slot, request.Action, request.Move) is null) || (capture && _media is null))
                {
                    Finish(slot, request, "canceled", "notReady");
                    continue;
                }
                if (CapabilityExchange.Remaining(request.IssuedAt, clock.GetUtcNow(), clock.GetElapsedTime(request.RequestedAt)) is not { } remaining)
                {
                    Finish(slot, request, "expired", null);
                    continue;
                }
                request.SentAt = clock.GetTimestamp();
                request.AnchorAt = link.AnchorAt;
                request.Remaining = remaining;
                if (IsOperation(request.Action)) request.GrantId = Permit(slot, request.Action, request.Move)!.Id;
                if (capture)
                {
                    request.Stream = request.Action == CapabilityAction.View ? new PictureStream(clock) : new MediaStream(slot.Capability, SnapshotImage.Bytes, clock);
                    request.Media = _media;
                    _media!.Receiver.Open(request.Id, request.Stream);
                }
                object command = request.Action switch
                {
                    CapabilityAction.Enable => new GrantCommand(request.Id, request.CorrelationId, request.IssuedAt, request.Generation,
                        slot.Capability, request.GrantMs),
                    CapabilityAction.Recover => new RecoverCommand(request.Id, request.CorrelationId, request.IssuedAt, request.Generation, slot.Capability),
                    CapabilityAction.Move => new MotionCommand(request.Id, request.CorrelationId, request.IssuedAt, request.Generation, request.GrantId, request.Move),
                    _ => new CaptureCommand(request.Id, request.CorrelationId, request.IssuedAt, request.Generation, request.GrantId, request.Action == CapabilityAction.View)
                };
                var type = request.Action switch
                {
                    CapabilityAction.Enable => "gateway.grant",
                    CapabilityAction.Recover => "gateway.recover",
                    CapabilityAction.Move => "device.motion",
                    _ => "device.capture"
                };
                return new CapabilityFrame(type, sessionId, seq, link.Anchor, remaining, command);
            }
            return null;
        }
    }

    internal void Acknowledge(DeviceCapabilityAck ack)
    {
        lock (_gate)
        {
            var slot = _slots[(int)ack.Capability];
            if (slot.Revoke is { SentAt: not null } revoke && Matches(ack, revoke.Id, revoke.CorrelationId, revoke.Generation))
            {
                if (ack.Result != "applied") throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
                slot.Revoke = null;
                slot.Uncertain = false;
                if (slot.Grant?.Id == revoke.GrantId) slot.Grant = null;
                if (revoke.ByOperator) slot.Last = new(revoke.Id, "disable", "applied", null);
                return;
            }
            // A late ACK changes nothing. The deadline check revokes the request.
            if (slot.Pending is not { SentAt: { } sent } request || !Matches(ack, request.Id, request.CorrelationId, request.Generation) ||
                clock.GetElapsedTime(sent) >= Window) return;
            if (ack.Result == "duplicate") { MakeUncertain(slot, request, "duplicate"); return; }
            if (ack.Result != "applied")
            {
                request.Stream?.End();
                if (request.Action == CapabilityAction.Recover && ack.Reason == "notFaulted") slot.Fault = null;
                if (IsOperation(request.Action) && ack.Reason is "disabled" or "muted") Forget(request.GrantId);
                Finish(slot, request, ack.Result, ack.Reason);
                return;
            }
            switch (request.Action)
            {
                case CapabilityAction.Enable:
                    slot.Grant = new(request.Id, request.AnchorAt, TimeSpan.FromMilliseconds(
                        request.GrantMs - (CapabilityExchange.TtlMs - request.Remaining) - 10));
                    break;
                case CapabilityAction.Recover:
                    slot.Fault = null;
                    break;
                default:
                    slot.Operation = new(request, clock.GetTimestamp());
                    slot.Pending = null;
                    slot.Last = new(request.Id, Name(request.Action), "running", null);
                    return;
            }
            Finish(slot, request, "applied", null);
        }
    }

    internal void End(DeviceCapabilityEnd end)
    {
        lock (_gate)
        {
            var slot = _slots[(int)end.Capability];
            if (slot.Operation is not { Ended: false } operation ||
                operation.Request.Id != end.CommandId || operation.Request.CorrelationId != end.CorrelationId ||
                operation.Request.Generation != end.OutputGeneration) return;
            operation.Ended = true;
            if (end.Result != "completed")
            {
                if (end.Reason is "mediaLost" or "revoked" or "grantExpired" or "muted") Forget(operation.Request.GrantId);
                // The device stopped on its own, so the Host must not stay armed.
                if (end.Reason is "stop" or "generation") _stopRequired = true;
                FinishOperation(slot, end.Result, end.Reason);
                return;
            }
            if (operation.VoidReason is { } reason) { FinishOperation(slot, "canceled", reason); return; }
            if (operation.Request.Stream is PictureStream) { FailTransfer("byteCount"); return; } // a view never completes
            if (operation.Request.Stream is not MediaStream stream) { FinishOperation(slot, "completed", null); return; }
            switch (stream.Complete(end.MediaBytes))
            {
                case StreamResult.Done: Keep(operation); break;
                case StreamResult.Failed: FailTransfer(operation.MediaLost ? "mediaLost" : "byteCount"); break;
            }
        }
    }

    internal void SetFaults(DeviceFault fault)
    {
        lock (_gate)
        {
            foreach (var slot in _slots)
            {
                slot.Fault = slot.Advertised ? fault.Faults.GetValueOrDefault(slot.Capability) : null;
                if (slot.Fault is not null) slot.Grant = null;
            }
        }
    }

    // True when the touch belongs to the current grant.
    internal bool Touch(DeviceHeadTouch touch)
    {
        lock (_gate)
        {
            var slot = _slots[(int)DeviceCapability.HeadTouch];
            if (slot.Grant is not { } grant || grant.Id != touch.GrantId) return false;
            _headTouches++;
            _lastZone = touch.Zone;
            _lastHeldMs = touch.HeldMs;
            return true;
        }
    }

    // Returns true when the Host has to send Stop. Throws when only closing is safe.
    internal bool CheckDeadlines()
    {
        lock (_gate)
        {
            foreach (var slot in _slots)
            {
                if (slot.Pending is { SentAt: { } sent } request && clock.GetElapsedTime(sent) >= Window) MakeUncertain(slot, request, null);
                if (slot.Revoke is { SentAt: { } revoked } && clock.GetElapsedTime(revoked) >= Window)
                    throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
                if (slot.Grant is { } grant && clock.GetElapsedTime(grant.AnchorAt) >= grant.Length)
                {
                    slot.Grant = null;
                    if (slot.Last?.Id == grant.Id) slot.Last = new(grant.Id, "enable", "ended", "grantExpired");
                }
            }
            foreach (var slot in _slots)
            {
                if (slot.Operation is not { } operation) continue;
                if (operation.Ended && operation.Request.Stream is { IsOverdue: true }) FailTransfer("mediaIncomplete");
                else if (!operation.Ended && clock.GetElapsedTime(operation.StartedAt) >= Limit(operation.Request))
                {
                    FinishOperation(slot, "failed", "noEnd");
                    _stopRequired = true;
                }
            }
            if (_snapshot is { } snapshot && clock.GetElapsedTime(snapshot.At) >= SnapshotLifetime) _snapshot = null;
            CheckMediaIdle();
            var stop = _stopRequired;
            _stopRequired = false;
            return stop;
        }
    }

    // Stop, disarm or generation change. Nothing survives except bookkeeping of
    // unanswered requests, which only an acknowledged Stop or a revoke clears.
    internal void Cancel()
    {
        lock (_gate)
        {
            _snapshot = null;
            ForgetView(null);
            _lookAround = false;
            foreach (var slot in _slots)
            {
                if (slot.Grant is { } grant)
                {
                    _stopping = true;
                    slot.Grant = null;
                    if (slot.Last?.Id == grant.Id) slot.Last = new(grant.Id, "enable", "ended", "stop");
                }
                // A sent recovery activates nothing and still gets its own ACK.
                if (slot.Pending is not { } request || request is { Action: CapabilityAction.Recover, SentAt: not null }) continue;
                slot.Uncertain |= request.SentAt.HasValue;
                request.Stream?.End();
                Finish(slot, request, "canceled", "stop");
            }
            foreach (var slot in _slots.Where(IsBusy))
            {
                _stopping = true;
                FinishOperation(slot, "canceled", "stop");
            }
        }
    }

    // The device ends the same grants when it receives the muted control. An
    // unanswered request is revoked, because its late ACK would look like a grant.
    internal void Mute()
    {
        lock (_gate)
        {
            foreach (var slot in _slots.Where(s => CapabilityExchange.EndsOnMute(s.Capability)))
            {
                if (slot.Pending is { Action: not CapabilityAction.Recover } request)
                {
                    if (request.SentAt.HasValue) MakeUncertain(slot, request, "muted");
                    else Finish(slot, request, "canceled", "muted");
                }
                if (slot.Grant is { } grant && slot.Last?.Id == grant.Id) slot.Last = new(grant.Id, "enable", "ended", "muted");
                slot.Grant = null;
                FinishOperation(slot, "canceled", "muted");
            }
        }
    }

    internal void StopAcknowledged()
    {
        lock (_gate)
        {
            _stopping = false;
            foreach (var slot in _slots) { slot.Uncertain = false; slot.Revoke = null; }
        }
    }

    internal void Close()
    {
        Cancel();
        lock (_gate)
        {
            _closed = true;
            _media?.Close();
            _media = null;
        }
    }

    internal bool AcceptsMedia
    {
        get { lock (_gate) { return !_closed && Camera.Advertised; } }
    }

    // The grant ACK and the media handshake travel on different connections.
    internal MediaBinding Bind(MediaHello media)
    {
        lock (_gate)
        {
            if (_closed || media.SessionId != sessionId || media.DeviceId != hello.DeviceId || media.BootId != hello.BootId ||
                media.ContractHash != hello.ContractHash || Camera.Uncertain || Camera.Revoke is not null) return MediaBinding.Rejected;
            if (Camera.Grant?.Id == media.GrantId) return MediaBinding.Ready;
            return Camera.Pending is { Action: CapabilityAction.Enable, SentAt: not null } pending && pending.Id == media.GrantId
                ? MediaBinding.Wait : MediaBinding.Rejected;
        }
    }

    internal bool Attach(MediaHello media, MediaConnection connection)
    {
        lock (_gate)
        {
            if (Bind(media) != MediaBinding.Ready) return false;
            if (_media is { } previous)
            {
                LoseStream(previous);
                previous.Close();
            }
            _media = connection;
            _mediaIdleAt = null;
            return true;
        }
    }

    internal void Detach(MediaConnection connection)
    {
        lock (_gate)
        {
            if (!ReferenceEquals(_media, connection)) return;
            _media = null;
            LoseStream(connection);
            // The device ends media grants with the connection. Revoking keeps both sides equal.
            if (Camera is { Grant: { } grant, Revoke: null })
            {
                if (Camera.Last?.Id == grant.Id) Camera.Last = new(grant.Id, "enable", "ended", "mediaLost");
                Camera.Revoke = new(Guid.NewGuid(), Guid.NewGuid(), grant.Id, false);
            }
        }
    }

    // False closes the media connection.
    internal bool Deliver(MediaConnection connection, ReadOnlySpan<byte> message)
    {
        lock (_gate)
        {
            if (!ReferenceEquals(_media, connection)) return false;
            switch (connection.Receiver.Accept(message))
            {
                case ChunkResult.Final when (Camera.Operation?.Request ?? Camera.Pending)?.Stream is PictureStream { Newest: { } picture }:
                    if (_viewReadAt is null) break;
                    _picture = picture;
                    _pictures++;
                    _viewTries = 0;
                    break;
                case ChunkResult.Invalid: return false;
                case ChunkResult.Done when Camera.Operation is { } operation: Keep(operation); break;
                case ChunkResult.Failed when Camera.Operation is { } operation: FailTransfer("byteCount"); break;
            }
            return true;
        }
    }

    internal (Guid Id, byte[] Pixels)? TakeSnapshotView()
    {
        lock (_gate)
        {
            return _snapshot is { } snapshot && clock.GetElapsedTime(snapshot.At) < SnapshotLifetime ? (snapshot.Id, snapshot.Pixels) : null;
        }
    }

    internal (IReadOnlyList<CapabilityState> Capabilities, HeadTouchState HeadTouch, CameraState Camera) Status()
    {
        lock (_gate)
        {
            return ([.. _slots.Select(State)], new(_headTouches, _lastZone, _lastHeldMs), new(_media is not null, _snapshot?.Id,
                _snapshot is { } snapshot ? Seconds(SnapshotLifetime - clock.GetElapsedTime(snapshot.At)) : null,
                !HasView ? "unsupported" : _viewReadAt is null ? "off" : _picture is null ? "starting" : "on", _viewReason));
        }
    }

    internal static IReadOnlyList<CapabilityState> NoCapabilities { get; } = [.. Enum.GetValues<DeviceCapability>().Select(c =>
        new CapabilityState(CapabilityExchange.Name(c), false, CapabilityExchange.IsImplemented(c), "off", null, false, null, null))];

    private CapabilityState State(Slot slot)
    {
        var implemented = CapabilityExchange.IsImplemented(slot.Capability);
        var state = slot.Uncertain || (_stopping && implemented) ? "uncertain"
            : slot.Revoke is not null || slot.Pending is { } waiting && !IsOperation(waiting.Action) ? "pending"
            : slot.Fault is not null ? "fault"
            : slot.Grant is not null ? "on" : "off";
        int? left = state == "on" ? Seconds(slot.Grant!.Length - clock.GetElapsedTime(slot.Grant.AnchorAt)) : null;
        return new(CapabilityExchange.Name(slot.Capability), slot.Advertised, implemented, state, left,
            slot.Pending is not null || slot.Revoke is not null || IsBusy(slot), slot.Fault, slot.Last);
    }

    private static int Seconds(TimeSpan left) => Math.Max(0, (int)Math.Ceiling(left.TotalSeconds));

    private static bool IsBusy(Slot slot) => slot.Operation is not null;
    private static bool IsOperation(CapabilityAction action) => action is CapabilityAction.Capture or CapabilityAction.Move or CapabilityAction.View;
    private static TimeSpan Limit(PendingRequest request) => request.Action switch
    {
        CapabilityAction.View => TimeSpan.FromMilliseconds(CapabilityExchange.ViewGrantMs) + Window,
        CapabilityAction.Capture => CaptureLimit,
        _ => MoveLimit
    };

    private static bool Matches(DeviceCapabilityAck ack, Guid id, Guid correlation, long generation) =>
        ack.CommandId == id && ack.CorrelationId == correlation && ack.OutputGeneration == generation;

    // Never resend. The revoke names the grant in use or the unanswered request itself.
    private void MakeUncertain(Slot slot, PendingRequest request, string? reason)
    {
        request.Stream?.End();
        // A gesture under the permission to look around: that one is taken back.
        var owner = IsOperation(request.Action) ? _slots.FirstOrDefault(s => s.Grant?.Id == request.GrantId) ?? slot : slot;
        owner.Uncertain = true;
        owner.Revoke ??= new(Guid.NewGuid(), Guid.NewGuid(), IsOperation(request.Action) ? request.GrantId : request.Id, false);
        Finish(slot, request, "noAck", reason);
    }

    private static void Finish(Slot slot, PendingRequest request, string result, string? reason)
    {
        slot.Pending = null;
        slot.Last = new(request.Id, Name(request.Action), result, reason);
    }

    private static void FinishOperation(Slot slot, string result, string? reason)
    {
        if (slot.Operation is not { } operation) return;
        operation.Request.Stream?.End();
        slot.Last = new(operation.Request.Id, Name(operation.Request.Action), result, reason);
        slot.Operation = null;
    }

    private void Keep(Operation operation)
    {
        var pixels = (operation.Request.Stream as MediaStream)?.Take();
        FinishOperation(Camera, "completed", null);
        if (pixels is not null) _snapshot = new(operation.Request.Id, pixels, clock.GetTimestamp());
    }

    private void FailTransfer(string reason)
    {
        FinishOperation(Camera, "failed", reason);
        if (Camera.Grant is { } grant) Camera.Revoke ??= new(Guid.NewGuid(), Guid.NewGuid(), grant.Id, false);
    }

    private static void VoidOperation(Slot slot)
    {
        if (slot.Operation is not { } operation) return;
        operation.Request.Stream?.End();
        operation.VoidReason = "revoked";
        if (operation.Ended) FinishOperation(slot, "canceled", "revoked");
    }

    private void LoseStream(MediaConnection connection)
    {
        if (Camera.Pending is { Stream: { } waiting } request && ReferenceEquals(request.Media, connection)) waiting.End();
        if (Camera.Operation is not { } operation || !ReferenceEquals(operation.Request.Media, connection) || operation.Request.Stream!.IsFinal) return;
        operation.MediaLost = true;
        if (operation.Ended) FailTransfer("mediaLost");
        else operation.Request.Stream.End();
    }

    // The device closes media without grants. This is only a backstop.
    private void CheckMediaIdle()
    {
        if (_media is null) return;
        if (Camera.Grant is not null || Camera.Pending is not null || Camera.Revoke is not null || Camera.Operation is not null) { _mediaIdleAt = null; return; }
        _mediaIdleAt ??= clock.GetTimestamp();
        if (clock.GetElapsedTime(_mediaIdleAt.Value) < MediaIdle) return;
        _media.Close();
        _media = null;
    }

    private static string Name(CapabilityAction action) => action switch
    {
        CapabilityAction.Enable => "enable",
        CapabilityAction.Disable => "disable",
        CapabilityAction.Recover => "recover",
        CapabilityAction.Move => "move",
        CapabilityAction.View => "view",
        _ => "capture"
    };

    private sealed class Slot(DeviceCapability capability, bool advertised)
    {
        internal DeviceCapability Capability { get; } = capability;
        internal bool Advertised { get; } = advertised;
        internal bool Uncertain { get; set; }
        internal PendingRequest? Pending { get; set; }
        internal Grant? Grant { get; set; }
        internal Revocation? Revoke { get; set; }
        internal Operation? Operation { get; set; }
        internal string? Fault { get; set; }
        internal CapabilityOutcome? Last { get; set; }
    }

    private sealed class PendingRequest(Guid id, Guid correlationId, CapabilityAction action, DateTimeOffset issuedAt, long requestedAt, long generation)
    {
        internal Guid Id { get; } = id;
        internal Guid CorrelationId { get; } = correlationId;
        internal CapabilityAction Action { get; } = action;
        internal DateTimeOffset IssuedAt { get; } = issuedAt;
        internal long RequestedAt { get; } = requestedAt;
        internal long Generation { get; } = generation;
        internal HeadMove Move { get; init; }
        internal int GrantMs { get; init; }
        internal long? SentAt { get; set; }
        internal long AnchorAt { get; set; }
        internal int Remaining { get; set; }
        internal Guid GrantId { get; set; }
        internal MediaTransfer? Stream { get; set; }
        internal MediaConnection? Media { get; set; }
    }

    private sealed class Revocation(Guid id, Guid correlationId, Guid grantId, bool byOperator)
    {
        internal Guid Id { get; } = id;
        internal Guid CorrelationId { get; } = correlationId;
        internal Guid GrantId { get; } = grantId;
        internal bool ByOperator { get; } = byOperator;
        internal long Generation { get; set; }
        internal long? SentAt { get; set; }
    }

    private sealed class Operation(PendingRequest request, long startedAt)
    {
        internal PendingRequest Request { get; } = request;
        internal long StartedAt { get; } = startedAt;
        internal bool Ended { get; set; }
        internal bool MediaLost { get; set; }
        internal string? VoidReason { get; set; }
    }

    private sealed record Grant(Guid Id, long AnchorAt, TimeSpan Length);
    private sealed record Snapshot(Guid Id, byte[] Pixels, long At);
}
