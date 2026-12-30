using Companion.Host.Contracts.Device;
using Companion.Host.Device;
using Companion.Tests.Support;
using Xunit;

namespace Companion.Tests.Host;

public sealed class CapabilitySessionTests
{
    private readonly ManualTimeProvider _clock = new(new(2026, 12, 26, 12, 0, 0, TimeSpan.Zero));
    private readonly Guid _id = Guid.NewGuid();
    private readonly DeviceHello _hello;
    private readonly CapabilitySession _session;
    private uint _seq = 2;

    public CapabilitySessionTests()
    {
        _hello = new(Guid.NewGuid(), Guid.NewGuid(), GatewaySettings.CapabilityWireRevision)
        { Advertised = Enum.GetValues<DeviceCapability>() };
        _session = new(_hello, _id, _clock);
    }

    private CapabilityLink Link(bool armed = true, bool ready = true, long generation = 0) =>
        new(armed, ready, generation, 2, _clock.GetTimestamp());
    private CapabilityReply Ask(CapabilityAction action, DeviceCapability capability = DeviceCapability.Camera, CapabilityLink? link = null) =>
        _session.Request(action, capability, link ?? Link());
    private object? Next() => _session.Next(Link(), ++_seq);
    private CapabilityState State(DeviceCapability capability = DeviceCapability.Camera) => _session.Status().Capabilities[(int)capability];
    private void Wait(int milliseconds) => _clock.Advance(TimeSpan.FromMilliseconds(milliseconds));

    private void Ack(object frame, string result = "applied", string? reason = null, DeviceCapability capability = DeviceCapability.Camera)
    {
        var (id, correlation) = Ids(frame);
        _session.Acknowledge(new(9, _id, id, correlation, capability, 0, result, reason));
    }

    private static (Guid Id, Guid Correlation) Ids(object frame) => frame switch
    {
        RevokeFrame revoke => (revoke.Id, revoke.CorrelationId),
        CapabilityFrame { Command: GrantCommand grant } => (grant.Id, grant.CorrelationId),
        CapabilityFrame { Command: RecoverCommand recover } => (recover.Id, recover.CorrelationId),
        CapabilityFrame { Command: CaptureCommand capture } => (capture.Id, capture.CorrelationId),
        CapabilityFrame { Command: MotionCommand move } => (move.Id, move.CorrelationId),
        _ => throw new InvalidOperationException()
    };

    private void End(object frame, string result, string? reason = null, int bytes = 0, DeviceCapability capability = DeviceCapability.Camera) =>
        _session.End(new(9, _id, Ids(frame).Id, Ids(frame).Correlation, capability, 0, result, reason, bytes));

    private Guid Enable(DeviceCapability capability = DeviceCapability.Camera)
    {
        Assert.True(Ask(CapabilityAction.Enable, capability).Accepted);
        var frame = Next()!;
        Ack(frame, capability: capability);
        Assert.Equal("on", State(capability).State);
        return Ids(frame).Id;
    }

    private MediaConnection OpenMedia(Guid grant)
    {
        var connection = new MediaConnection(new CancellationTokenSource());
        Assert.True(_session.Attach(Hello(grant), connection));
        return connection;
    }

    private MediaHello Hello(Guid grant) => new(_id, _hello.DeviceId, _hello.BootId, grant, _hello.ContractHash);

    private (MediaConnection Media, object Capture) StartCapture()
    {
        var media = OpenMedia(Enable());
        Assert.True(Ask(CapabilityAction.Capture).Accepted);
        var frame = Next()!;
        Ack(frame);
        Assert.Equal("running", State().LastResult!.Result);
        return (media, frame);
    }

    private bool Send(MediaConnection media, object capture, int from = 0, int to = 38)
    {
        for (var index = from; index < to; index++)
            if (!_session.Deliver(media, CapabilityContract.Chunk(1, (uint)index, Ids(capture).Id, index == 37 ? 2936 : 4072, index == 37))) return false;
        return true;
    }

    [Fact]
    public void NothingIsSentWithoutAnOperatorRequest()
    {
        Assert.Null(Next());
        Assert.All(_session.Status().Capabilities, c => Assert.Equal("off", c.State));
        Assert.False(_session.Touch(new(3, _id, Guid.NewGuid(), Guid.NewGuid(), 1, 100, 1)));
        Assert.Null(Next());
    }

    [Theory]
    [InlineData(DeviceCapability.Speaker)]
    [InlineData(DeviceCapability.Microphone)]
    public void UnimplementedCapabilitiesAreShownButNeverGranted(DeviceCapability capability)
    {
        Assert.True(State(capability).Advertised);
        Assert.False(State(capability).Implemented);
        foreach (var action in new[] { CapabilityAction.Enable, CapabilityAction.Disable, CapabilityAction.Recover })
            Assert.Equal("notImplemented", Ask(action, capability).Reason);
        Assert.Null(Next());
    }

    private object StartMove(HeadMove move = HeadMove.Left)
    {
        Assert.True(_session.Request(CapabilityAction.Move, DeviceCapability.Motion, Link(), move).Accepted);
        var frame = Next()!;
        Ack(frame, capability: DeviceCapability.Motion);
        Assert.Equal("running", State(DeviceCapability.Motion).LastResult!.Result);
        return frame;
    }

    [Fact]
    public void MovesNeedTheMotionGrantAndRunOneAtATimeNextToThePhoto()
    {
        Assert.Equal("off", Ask(CapabilityAction.Move, DeviceCapability.Motion).Reason);
        Enable(DeviceCapability.IdleMotion);
        Assert.Equal("off", Ask(CapabilityAction.Move, DeviceCapability.Motion).Reason);
        var grant = Enable(DeviceCapability.Motion);
        var (_, capture) = StartCapture();
        var move = StartMove();
        var command = Assert.IsType<MotionCommand>(Assert.IsType<CapabilityFrame>(move).Command);
        Assert.Equal((grant, "turn", "left", "small"), (command.GrantId, command.Action, command.Direction, command.Amount));
        Assert.Equal("busy", Ask(CapabilityAction.Move, DeviceCapability.Motion).Reason);
        End(move, "completed", capability: DeviceCapability.Motion);
        Assert.Equal(("completed", "running"), (State(DeviceCapability.Motion).LastResult!.Result, State().LastResult!.Result));
        End(capture, "failed", "hardware");
        StartMove(HeadMove.Center);
    }

    [Fact]
    public void YesAndNoMayUseThePermissionToLookAround()
    {
        var idle = Enable(DeviceCapability.IdleMotion);
        Assert.Equal("off", _session.Request(CapabilityAction.Move, DeviceCapability.Motion, Link(), HeadMove.Left).Reason);
        var move = StartMove(HeadMove.Shake);
        var command = Assert.IsType<MotionCommand>(Assert.IsType<CapabilityFrame>(move).Command);
        Assert.Equal((idle, "shake", "small"), (command.GrantId, command.Action, command.Amount));
        End(move, "completed", capability: DeviceCapability.Motion);
        End(StartMove(HeadMove.Nod), "canceled", "grantExpired", capability: DeviceCapability.Motion);
        Assert.Equal("off", State(DeviceCapability.IdleMotion).State);
        var motion = Enable(DeviceCapability.Motion);
        Enable(DeviceCapability.IdleMotion);
        Assert.Equal(motion, ((MotionCommand)((CapabilityFrame)StartMove(HeadMove.Nod)).Command).GrantId);
    }

    [Fact]
    public void AnUnansweredGestureTakesBackThePermissionItUsed()
    {
        var idle = Enable(DeviceCapability.IdleMotion);
        Assert.True(_session.Request(CapabilityAction.Move, DeviceCapability.Motion, Link(), HeadMove.Nod).Accepted);
        Assert.NotNull(Next());
        Wait(2000);
        Assert.False(_session.CheckDeadlines());
        var revoke = Assert.IsType<RevokeFrame>(Next());
        Assert.Equal((DeviceCapability.IdleMotion, idle), (revoke.Capability, revoke.GrantId));
        Assert.Equal("off", _session.Request(CapabilityAction.Move, DeviceCapability.Motion, Link(), HeadMove.Nod).Reason);
        Ack(revoke, capability: DeviceCapability.IdleMotion);
        Assert.Equal(("off", "noAck"), (State(DeviceCapability.IdleMotion).State, State(DeviceCapability.Motion).LastResult!.Result));
    }

    [Fact]
    public void AMoveWithoutEndLeadsToStop()
    {
        Enable(DeviceCapability.Motion);
        StartMove();
        Wait(6999);
        Assert.False(_session.CheckDeadlines());
        Wait(1);
        Assert.True(_session.CheckDeadlines());
        Assert.Equal("noEnd", State(DeviceCapability.Motion).LastResult!.Reason);
    }

    [Fact]
    public void StopEndsAMoveAndTheLooks()
    {
        Enable(DeviceCapability.IdleMotion);
        Enable(DeviceCapability.Motion);
        StartMove();
        _session.Cancel();
        _session.StopAcknowledged();
        Assert.Equal(("off", "stop"), (State(DeviceCapability.Motion).State, State(DeviceCapability.Motion).LastResult!.Reason));
        Assert.Equal("off", State(DeviceCapability.IdleMotion).State);
    }

    [Fact]
    public void MuteEndsMotionButNotTouchOrCamera()
    {
        Enable();
        Enable(DeviceCapability.HeadTouch);
        Enable(DeviceCapability.IdleMotion);
        Enable(DeviceCapability.Motion);
        StartMove();
        _session.Mute();
        Assert.Equal(("off", "muted"), (State(DeviceCapability.Motion).State, State(DeviceCapability.Motion).LastResult!.Reason));
        Assert.Equal("off", State(DeviceCapability.IdleMotion).State);
        Assert.Equal(("on", "on"), (State().State, State(DeviceCapability.HeadTouch).State));
        Assert.Equal("muted", Ask(CapabilityAction.Enable, DeviceCapability.IdleMotion, Link() with { Muted = true }).Reason);
        Assert.Null(Next());
    }

    [Fact]
    public void MuteRevokesAGrantThatIsStillUnanswered()
    {
        Assert.True(Ask(CapabilityAction.Enable, DeviceCapability.IdleMotion).Accepted);
        var grant = Next()!;
        _session.Mute();
        Ack(grant, capability: DeviceCapability.IdleMotion);
        Assert.Equal("uncertain", State(DeviceCapability.IdleMotion).State);
        var revoke = Assert.IsType<RevokeFrame>(Next());
        Assert.Equal(Ids(grant).Id, revoke.GrantId);
        Ack(revoke, capability: DeviceCapability.IdleMotion);
        Assert.Equal("off", State(DeviceCapability.IdleMotion).State);
    }

    private object Look()
    {
        _session.LookAround(Link());
        var frame = Assert.IsType<CapabilityFrame>(Next());
        Assert.Equal(DeviceCapability.IdleMotion, Assert.IsType<GrantCommand>(frame.Command).Capability);
        return frame;
    }

    [Fact]
    public void ArmingLetsTheRobotLookAroundAndRenewsIt()
    {
        _session.LookAround(Link());
        Assert.Null(Next());
        _session.WantLookAround();
        _session.LookAround(Link(armed: false));
        _session.LookAround(Link() with { Muted = true });
        Assert.Null(Next());
        Ack(Look(), capability: DeviceCapability.IdleMotion);
        _session.LookAround(Link());
        Assert.Null(Next());
        Wait(3_600_000);
        _session.CheckDeadlines();
        Ack(Look(), capability: DeviceCapability.IdleMotion);
        _session.Mute();
        Ack(Look(), capability: DeviceCapability.IdleMotion);
        Assert.Equal("on", State(DeviceCapability.IdleMotion).State);
    }

    [Fact]
    public void LookingAroundStaysOffAfterStopOrTheOwnersSwitch()
    {
        _session.WantLookAround();
        Ack(Look(), capability: DeviceCapability.IdleMotion);
        Assert.True(Ask(CapabilityAction.Disable, DeviceCapability.IdleMotion).Accepted);
        Ack(Next()!, capability: DeviceCapability.IdleMotion);
        _session.LookAround(Link());
        Assert.Null(Next());
        Enable(DeviceCapability.IdleMotion);
        _session.Cancel();
        _session.StopAcknowledged();
        _session.LookAround(Link());
        Assert.Null(Next());
    }

    [Fact]
    public void LookingAroundIsNotAskedForWithoutEnd()
    {
        _session.WantLookAround();
        for (var i = 0; i < 3; i++) Ack(Look(), "rejected", "busy", DeviceCapability.IdleMotion);
        _session.LookAround(Link());
        Assert.Null(Next());
        _session.WantLookAround();
        _session.SetFaults(new(9, _id, new Dictionary<DeviceCapability, string> { [DeviceCapability.IdleMotion] = "hardware" }, 1));
        _session.LookAround(Link());
        Assert.Null(Next());
    }

    [Fact]
    public void LooksStayAllowedForAnHour()
    {
        Enable(DeviceCapability.IdleMotion);
        Wait(3_599_000);
        _session.CheckDeadlines();
        Assert.Equal("on", State(DeviceCapability.IdleMotion).State);
        Wait(1000);
        _session.CheckDeadlines();
        Assert.Equal("grantExpired", State(DeviceCapability.IdleMotion).LastResult!.Reason);
    }

    [Fact]
    public void RequestsNeedArmFreshLinkAndAdvertisement()
    {
        Assert.Equal("disarmed", Ask(CapabilityAction.Enable, link: Link(armed: false)).Reason);
        Assert.Equal("notReady", Ask(CapabilityAction.Enable, link: Link(ready: false)).Reason);
        Assert.Equal("off", Ask(CapabilityAction.Capture).Reason);
        Assert.Equal("off", Ask(CapabilityAction.Disable).Reason);
        Assert.Equal("notFaulted", Ask(CapabilityAction.Recover).Reason);
        var bare = new CapabilitySession(_hello with { Advertised = [] }, _id, _clock);
        Assert.Equal("notAdvertised", bare.Request(CapabilityAction.Enable, DeviceCapability.Camera, Link()).Reason);
    }

    [Fact]
    public void OnlyOneRequestIsOutstandingAndTheGrantExpiresByItself()
    {
        Assert.True(Ask(CapabilityAction.Enable).Accepted);
        Assert.Equal("pending", Ask(CapabilityAction.Enable).Reason);
        var frame = Assert.IsType<CapabilityFrame>(Next());
        Assert.Equal(60_000, Assert.IsType<GrantCommand>(frame.Command).DurationMs);
        Assert.Null(Next());
        Ack(frame);
        Assert.Equal((60, "alreadyOn"), (State().SecondsLeft, Ask(CapabilityAction.Enable).Reason));
        Wait(59_989);
        Assert.False(_session.CheckDeadlines());
        Assert.Equal("on", State().State);
        Wait(1);
        _session.CheckDeadlines();
        Assert.Equal(("off", "ended", "grantExpired"), (State().State, State().LastResult!.Result, State().LastResult!.Reason));
        Assert.Null(Next());
    }

    [Fact]
    public void LatchedRequestIsDroppedWhenItCanNoLongerStart()
    {
        Ask(CapabilityAction.Enable);
        Assert.Null(_session.Next(Link(generation: 1), 3));
        Assert.Equal("canceled", State().LastResult!.Result);
        Ask(CapabilityAction.Enable);
        Wait(1_990);
        Assert.Null(Next());
        Assert.Equal("expired", State().LastResult!.Result);
    }

    [Fact]
    public void MissingGrantAckIsUncertainUntilTheRevokeIsAcknowledged()
    {
        Ask(CapabilityAction.Enable);
        var grant = Next()!;
        Wait(1_999);
        _session.CheckDeadlines();
        Assert.Equal("pending", State().State);
        Wait(1);
        Ack(grant);
        Assert.Equal("pending", State().State);
        _session.CheckDeadlines();
        Assert.Equal(("uncertain", "noAck"), (State().State, State().LastResult!.Result));
        var revoke = Assert.IsType<RevokeFrame>(Next());
        Assert.Equal(Ids(grant).Id, revoke.GrantId);
        Ack(grant);
        Assert.Equal("uncertain", State().State);
        Assert.Equal("uncertain", Ask(CapabilityAction.Enable).Reason);
        Assert.Null(Next());
        Ack(revoke);
        Assert.Equal("off", State().State);
        Assert.NotEqual(Ids(grant).Id, Enable());
    }

    [Fact]
    public void MissingRevokeAckClosesTheSession()
    {
        Enable();
        Ask(CapabilityAction.Disable);
        Assert.IsType<RevokeFrame>(Next());
        Wait(1_999);
        _session.CheckDeadlines();
        Wait(1);
        Assert.Throws<DeviceProtocolException>(() => _session.CheckDeadlines());
    }

    [Fact]
    public void AckMustMatchCapabilityCorrelationAndGeneration()
    {
        Ask(CapabilityAction.Enable);
        var (id, correlation) = Ids(Next()!);
        _session.Acknowledge(new(3, _id, id, Guid.NewGuid(), DeviceCapability.Camera, 0, "applied", null));
        _session.Acknowledge(new(4, _id, id, correlation, DeviceCapability.Camera, 1, "applied", null));
        _session.Acknowledge(new(5, _id, id, correlation, DeviceCapability.HeadTouch, 0, "applied", null));
        Assert.Equal("pending", State().State);
        _session.Acknowledge(new(6, _id, id, correlation, DeviceCapability.Camera, 0, "rejected", "busy"));
        Assert.Equal(("off", "rejected", "busy"), (State().State, State().LastResult!.Result, State().LastResult!.Reason));
    }

    [Fact]
    public void DisableWorksWithoutArmAndCancelsAnUnsentRequest()
    {
        Enable();
        var reply = Ask(CapabilityAction.Disable, link: Link(armed: false, ready: false));
        Assert.True(reply.Accepted);
        Assert.Equal(reply.RequestId, Ask(CapabilityAction.Disable).RequestId);
        Ack(Next()!);
        Assert.Equal(("off", "disable", "applied"), (State().State, State().LastResult!.Action, State().LastResult!.Result));
        Ask(CapabilityAction.Enable);
        Assert.True(Ask(CapabilityAction.Disable).Accepted);
        Assert.Null(Next());
        Assert.Equal("off", State().State);
    }

    [Fact]
    public void StopEndsEverythingAndOnlyItsAckClearsTheState()
    {
        var (media, capture) = StartCapture();
        Enable(DeviceCapability.HeadTouch);
        Assert.True(Send(media, capture, 0, 10));
        _session.Cancel();
        Assert.Equal("uncertain", State().State);
        Assert.Equal(("canceled", "stop"), (State().LastResult!.Result, State().LastResult!.Reason));
        // Chunks already on the way are discarded, then close the connection.
        Assert.True(Send(media, capture, 10, 20));
        Wait(2_000);
        Assert.False(Send(media, capture, 20, 21));
        End(capture, "completed", bytes: 153_600);
        Assert.Null(_session.TakeSnapshotView());
        _session.StopAcknowledged();
        Assert.All(_session.Status().Capabilities, c => Assert.Equal("off", c.State));
        Assert.False(_session.CheckDeadlines());
        Assert.Null(Next());
    }

    [Fact]
    public void StopKeepsAnUnansweredGrantUncertainUntilAcknowledged()
    {
        Ask(CapabilityAction.Enable);
        var grant = Next()!;
        _session.Cancel();
        Ack(grant);
        Assert.Equal("uncertain", State().State);
        _session.StopAcknowledged();
        Assert.Equal("off", State().State);
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void SnapshotNeedsEndAndFinalChunkInEitherOrder(bool endFirst)
    {
        var (media, capture) = StartCapture();
        Assert.True(Send(media, capture, 0, 37));
        if (endFirst) End(capture, "completed", bytes: 153_600);
        Assert.Null(_session.TakeSnapshotView());
        Assert.Equal("busy", Ask(CapabilityAction.Capture).Reason);
        Assert.True(Send(media, capture, 37));
        if (!endFirst) End(capture, "completed", bytes: 153_600);
        Assert.Equal(Ids(capture).Id, _session.TakeSnapshotView()!.Value.Id);
        Assert.Equal("completed", State().LastResult!.Result);
        // A new capture drops the previous image at once.
        Assert.True(Ask(CapabilityAction.Capture).Accepted);
        Assert.Null(_session.TakeSnapshotView());
    }

    [Fact]
    public void SnapshotExpiresAndStopDropsIt()
    {
        var (media, capture) = StartCapture();
        Send(media, capture);
        End(capture, "completed", bytes: 153_600);
        Assert.Equal(60, _session.Status().Camera.SnapshotSecondsLeft);
        Wait(60_000);
        Assert.Null(_session.TakeSnapshotView());
        _session.CheckDeadlines();
        Assert.Null(_session.Status().Camera.SnapshotId);
    }

    [Theory]
    [InlineData(38, 153_598, "byteCount")]
    [InlineData(20, 153_600, "mediaIncomplete")]
    public void InconsistentTransferIsDiscardedAndRevoked(int chunks, int bytes, string reason)
    {
        var (media, capture) = StartCapture();
        Send(media, capture, 0, chunks);
        End(capture, "completed", bytes: bytes);
        Wait(2_000);
        Assert.False(_session.CheckDeadlines());
        Assert.Equal(("failed", reason), (State().LastResult!.Result, State().LastResult!.Reason));
        Assert.Null(_session.TakeSnapshotView());
        Assert.IsType<RevokeFrame>(Next());
    }

    [Fact]
    public void MissingEndLeadsToStop()
    {
        var (_, capture) = StartCapture();
        Wait(11_999);
        Assert.False(_session.CheckDeadlines());
        Wait(1);
        Assert.True(_session.CheckDeadlines());
        Assert.False(_session.CheckDeadlines());
        End(capture, "completed", bytes: 153_600);
        Assert.Null(_session.TakeSnapshotView());
    }

    [Fact]
    public void DeviceSideStopAlsoStopsTheHost()
    {
        var (_, capture) = StartCapture();
        End(capture, "canceled", "stop");
        Assert.True(_session.CheckDeadlines());
    }

    [Fact]
    public void MissingCaptureAckRevokesTheGrantInUse()
    {
        var grant = Enable();
        var media = OpenMedia(grant);
        Ask(CapabilityAction.Capture);
        var capture = Next()!;
        Assert.True(Send(media, capture, 0, 2));
        Wait(2_000);
        _session.CheckDeadlines();
        Assert.Equal(grant, Assert.IsType<RevokeFrame>(Next()).GrantId);
        End(capture, "completed", bytes: 153_600);
        Assert.Equal("uncertain", State().State);
        Assert.Null(_session.TakeSnapshotView());
    }

    [Fact]
    public void FaultBlocksUntilRecoveredWithoutArm()
    {
        Enable();
        _session.SetFaults(new(3, _id, new Dictionary<DeviceCapability, string> { [DeviceCapability.Camera] = "hardware" }, 1));
        Assert.Equal(("fault", "hardware", "faulted"), (State().State, State().Fault, Ask(CapabilityAction.Enable).Reason));
        Assert.Equal("off", State(DeviceCapability.HeadTouch).State);
        var disarmed = Link(armed: false);
        Assert.True(Ask(CapabilityAction.Recover, link: disarmed).Accepted);
        var recover = _session.Next(disarmed, 5)!;
        Ack(recover);
        Assert.Equal(("off", null), (State().State, State().Fault));
    }

    [Fact]
    public void HeadTouchCountsOnlyForTheCurrentGrant()
    {
        var grant = Enable(DeviceCapability.HeadTouch);
        Assert.True(_session.Touch(new(3, _id, Guid.NewGuid(), grant, 2, 180, 1)));
        Assert.False(_session.Touch(new(4, _id, Guid.NewGuid(), Guid.NewGuid(), 3, 10, 1)));
        Assert.Equal(new HeadTouchState(1, 2, 180), _session.Status().HeadTouch);
        Assert.Null(Next());
    }

    [Fact]
    public void MediaBindingMustMatchEveryField()
    {
        var grant = Enable();
        var valid = Hello(grant);
        Assert.Equal(MediaBinding.Ready, _session.Bind(valid));
        foreach (var other in new[] { valid with { SessionId = Guid.NewGuid() }, valid with { DeviceId = Guid.NewGuid() },
            valid with { BootId = Guid.NewGuid() }, valid with { GrantId = Guid.NewGuid() }, valid with { ContractHash = new string('1', 64) } })
        {
            Assert.Equal(MediaBinding.Rejected, _session.Bind(other));
            Assert.False(_session.Attach(other, new MediaConnection(new CancellationTokenSource())));
        }
        Assert.False(_session.Status().Camera.MediaConnected);
        _session.Close();
        Assert.Equal(MediaBinding.Rejected, _session.Bind(valid));
    }

    [Fact]
    public void MediaHelloWaitsForTheGrantAck()
    {
        Ask(CapabilityAction.Enable);
        var grant = Next()!;
        Assert.Equal(MediaBinding.Wait, _session.Bind(Hello(Ids(grant).Id)));
        Ack(grant);
        Assert.Equal(MediaBinding.Ready, _session.Bind(Hello(Ids(grant).Id)));
    }

    [Fact]
    public void LosingMediaEndsTheGrantAndVoidsTheTransfer()
    {
        var (media, capture) = StartCapture();
        Send(media, capture, 0, 5);
        _session.Detach(media);
        Assert.IsType<RevokeFrame>(Next());
        End(capture, "failed", "mediaLost", 20_360);
        Assert.Equal(("failed", "mediaLost"), (State().LastResult!.Result, State().LastResult!.Reason));
        Assert.False(_session.Deliver(media, CapabilityContract.Chunk(1, 5, Ids(capture).Id, 4072, false)));
    }

    [Fact]
    public void StreamsDoNotMoveToAReplacementConnection()
    {
        var grant = Enable();
        var first = OpenMedia(grant);
        Ask(CapabilityAction.Capture);
        var capture = Next()!;
        Ack(capture);
        Assert.True(Send(first, capture, 0, 5));
        var second = OpenMedia(grant);
        Assert.False(Send(first, capture, 5, 6));
        Assert.False(Send(second, capture, 5, 6));
        End(capture, "completed", bytes: 153_600);
        Assert.Null(_session.TakeSnapshotView());
    }

    private static byte[] Jpeg(int size, byte fill = 7)
    {
        var data = new byte[size];
        Array.Fill(data, fill);
        (data[0], data[1], data[^2], data[^1]) = (0xFF, 0xD8, 0xFF, 0xD9);
        return data;
    }

    private bool SendPicture(MediaConnection media, object view, byte[] picture, ref uint index)
    {
        for (var at = 0; at < picture.Length; at += 4072)
        {
            var size = Math.Min(4072, picture.Length - at);
            var chunk = CapabilityContract.Chunk(4, index++, Ids(view).Id, size, at + size == picture.Length);
            picture.AsSpan(at, size).CopyTo(chunk.AsSpan(24));
            if (!_session.Deliver(media, chunk)) return false;
        }
        return true;
    }

    private (MediaConnection Media, object View, Guid Grant) StartView()
    {
        Assert.True(_session.StartView(Link()).Accepted);
        var (media, view, grant) = FollowView();
        return (media, view, grant);
    }

    private (MediaConnection Media, object View, Guid Grant) FollowView()
    {
        var grant = Next()!;
        Assert.Equal(300_000, Assert.IsType<GrantCommand>(((CapabilityFrame)grant).Command).DurationMs);
        Ack(grant);
        Assert.Null(Next()); // waits for the media connection
        var media = OpenMedia(Ids(grant).Id);
        var view = Next()!;
        Assert.Equal("qvgaJpegView", Assert.IsType<CaptureCommand>(((CapabilityFrame)view).Command).Profile);
        Ack(view);
        Assert.Null(Next());
        return (media, view, Ids(grant).Id);
    }

    [Fact]
    public void AViewKeepsOnlyTheNewestPictureUntilNobodyLooks()
    {
        Assert.Equal("off", _session.Status().Camera.View);
        Assert.Null(_session.Picture(0));
        var (media, view, grant) = StartView();
        Assert.Equal(("starting", true), (_session.Status().Camera.View, _session.StartView(Link()).Accepted));
        var index = 0u;
        Assert.True(SendPicture(media, view, Jpeg(9_001, 1), ref index));
        Assert.True(SendPicture(media, view, Jpeg(4_072, 2), ref index));
        Assert.Equal("on", _session.Status().Camera.View);
        var newest = _session.Picture(0)!.Value;
        Assert.Equal((2u, 4_072, (byte)2), (newest.Number, newest.Jpeg!.Length, newest.Jpeg[5]));
        Assert.Null(_session.Picture(2)!.Value.Jpeg);
        Assert.Equal("busy", Ask(CapabilityAction.Capture).Reason);
        // Longer than a photo may take, then the page is gone.
        for (var second = 0; second < 40; second++) { Wait(1_000); Assert.False(_session.CheckDeadlines()); _session.Picture(2); Assert.Null(Next()); }
        Wait(5_000);
        Assert.Equal(grant, Assert.IsType<RevokeFrame>(Next()).GrantId);
        Assert.Equal(("off", "notWatched"), (_session.Status().Camera.View, _session.Status().Camera.ViewReason));
        Assert.Null(_session.Picture(0));
    }

    [Fact]
    public void AViewGoesOnWithANewGrantAfterTheOldConnectionClosed()
    {
        var (media, view, _) = StartView();
        var index = 0u;
        SendPicture(media, view, Jpeg(5_000), ref index);
        for (var second = 0; second < 299; second++) { Wait(1_000); _session.Picture(1); Assert.False(_session.CheckDeadlines()); }
        End(view, "canceled", "grantExpired");
        Assert.Null(Next());
        Assert.Equal("on", _session.Status().Camera.View);
        _session.Detach(media);
        (media, view, _) = FollowView();
        index = 0;
        Assert.True(SendPicture(media, view, Jpeg(6_000), ref index));
        Assert.Equal(2u, _session.Picture(1)!.Value.Number);
        Assert.True(_session.StopView().Accepted);
        var revoke = Assert.IsType<RevokeFrame>(Next());
        Ack(revoke);
        End(view, "canceled", "revoked");
        Assert.Equal(("off", "off", null), (State().State, _session.Status().Camera.View, _session.Status().Camera.ViewReason));
        Assert.Equal("off", _session.StopView().Reason);
        Assert.Null(Next());
    }

    [Fact]
    public void StopAFaultAndEndlessFailuresEndTheView()
    {
        StartView();
        _session.Cancel();
        Assert.Equal("off", _session.Status().Camera.View);
        Assert.Null(_session.Picture(0));

        _session.StopAcknowledged();
        var (media, view, _) = StartViewAfter();
        var tries = 0;
        while (_session.Status().Camera.View != "off")
        {
            End(view, "failed", "noFrame");
            if (Next() is not CapabilityFrame next) break;
            Assert.True(++tries < 10);
            Ack(view = next);
        }
        Assert.Equal(("off", "noFrame"), (_session.Status().Camera.View, _session.Status().Camera.ViewReason));
        _session.SetFaults(new(3, _id, new Dictionary<DeviceCapability, string> { [DeviceCapability.Camera] = "hardware" }, 1));
        Assert.False(_session.StartView(Link()).Accepted);
        _session.Detach(media);

        (MediaConnection, object, Guid) StartViewAfter()
        {
            Assert.True(_session.StartView(Link()).Accepted);
            Wait(5_000); _session.CheckDeadlines(); Wait(1); // the first connection closes by the backstop
            _session.CheckDeadlines(); _session.Picture(0);
            for (var i = 0; i < 6; i++) { Wait(1_000); _session.CheckDeadlines(); _session.Picture(0); }
            return FollowView();
        }
    }

    [Theory]
    [InlineData("kind")]
    [InlineData("index")]
    [InlineData("not a picture")]
    [InlineData("too large")]
    public void AWrongPictureClosesTheConnection(string wrong)
    {
        var (media, view, _) = StartView();
        var index = wrong == "index" ? 1u : 0;
        if (wrong == "kind") Assert.False(_session.Deliver(media, CapabilityContract.Chunk(1, 0, Ids(view).Id, 4072, false)));
        else Assert.False(SendPicture(media, view, wrong switch { "too large" => Jpeg(65_537), "index" => Jpeg(5_000), _ => new byte[5_000] }, ref index));
        Assert.Null(_session.Picture(0)!.Value.Jpeg);
    }

    [Fact]
    public void ARobotWithoutTheViewSaysSo()
    {
        var hello = _hello with { ContractHash = GatewaySettings.PreviousCapabilityWireRevision };
        var session = new CapabilitySession(hello, _id, _clock);
        Assert.Equal(("unsupported", "notSupported"), (session.Status().Camera.View, session.StartView(Link()).Reason));
    }
}
