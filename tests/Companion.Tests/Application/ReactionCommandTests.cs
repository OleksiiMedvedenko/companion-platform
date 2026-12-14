using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Tests.Support;
using Xunit;

namespace Companion.Tests.Application;

public sealed class ReactionCommandTests
{
    private readonly ManualTimeProvider _clock = new(new(2026, 12, 14, 12, 0, 0, TimeSpan.Zero));

    [Fact]
    public void CommandUsesHostTimeAndExpiresAtTtlBoundary()
    {
        var service = new SimulationService(new(), _clock);
        var input = Create(PetEventKind.HeadTouch) with { Timestamp = _clock.GetUtcNow().AddDays(-1) };
        var result = service.Process(input, TestContext.Current.CancellationToken);
        var command = Assert.IsType<ReactionCommand>(result.Command);
        Assert.NotEqual(Guid.Empty, command.Id);
        Assert.Equal(input.CorrelationId, command.CorrelationId);
        Assert.Equal(_clock.GetUtcNow(), command.IssuedAt);
        Assert.Equal(1, command.V);
        Assert.Equal("device.reaction", command.Type);
        Assert.Equal(result.Reaction, command.Payload);
        Assert.False(command.IsExecutable(result.State, command.IssuedAt.AddMilliseconds(-1)));
        Assert.True(command.IsExecutable(result.State, command.IssuedAt.AddMilliseconds(1999)));
        Assert.False(command.IsExecutable(result.State, command.IssuedAt.AddMilliseconds(2000)));
        Assert.Null(service.Process(input, TestContext.Current.CancellationToken).Command);
    }

    [Fact]
    public void StopInvalidatesIssuedCommandEvenAfterResume()
    {
        var service = new SimulationService(new(), _clock);
        var first = service.Process(Create(PetEventKind.HeadTouch), TestContext.Current.CancellationToken);
        var command = Assert.IsType<ReactionCommand>(first.Command);
        var stopEvent = Create(PetEventKind.Stop);
        var stop = service.Process(stopEvent, TestContext.Current.CancellationToken);
        Assert.Equal(EventOutcome.Applied, stop.Outcome);
        Assert.True(stop.State.IsStopped);
        Assert.Null(stop.Command);
        Assert.False(command.IsExecutable(stop.State, _clock.GetUtcNow()));
        Assert.Equal(EventOutcome.Suppressed, service.Process(Create(PetEventKind.DesktopLogin), TestContext.Current.CancellationToken).Outcome);
        var resume = service.Process(Create(PetEventKind.Resume), TestContext.Current.CancellationToken);
        Assert.False(resume.State.IsStopped);
        Assert.False(command.IsExecutable(resume.State, _clock.GetUtcNow()));
        Assert.Equal(EventOutcome.Duplicate, service.Process(stopEvent, TestContext.Current.CancellationToken).Outcome);
        Assert.NotNull(service.Process(Create(PetEventKind.DesktopLogin), TestContext.Current.CancellationToken).Command);
    }

    [Fact]
    public void MuteAllowsFaceButBlocksAudioAndMotionUntilExplicitUnmute()
    {
        var service = new SimulationService(new(), _clock);
        var mute = service.Process(Create(PetEventKind.Mute), TestContext.Current.CancellationToken);
        Assert.Equal(EventOutcome.Applied, mute.Outcome);
        Assert.True(mute.State.IsMuted);
        Assert.Equal(EventOutcome.Suppressed, service.Process(Create(PetEventKind.Mute), TestContext.Current.CancellationToken).Outcome);
        Assert.False(ActionArbiter.Allows(mute.State, ActionResource.Audio));
        Assert.False(ActionArbiter.Allows(mute.State, ActionResource.Motion));
        Assert.NotNull(service.Process(Create(PetEventKind.HeadTouch), TestContext.Current.CancellationToken).Command);
        service.Process(Create(PetEventKind.Stop), TestContext.Current.CancellationToken);
        var resumed = service.Process(Create(PetEventKind.Resume), TestContext.Current.CancellationToken);
        Assert.True(resumed.State.IsMuted);
        var unmuted = service.Process(Create(PetEventKind.Unmute), TestContext.Current.CancellationToken);
        Assert.True(ActionArbiter.Allows(unmuted.State, ActionResource.Audio));
        Assert.True(ActionArbiter.Allows(unmuted.State, ActionResource.Motion));
    }

    [Fact]
    public void UnmuteCannotOverrideStop()
    {
        var service = new SimulationService(new(), _clock);
        service.Process(Create(PetEventKind.Mute), TestContext.Current.CancellationToken);
        service.Process(Create(PetEventKind.Stop), TestContext.Current.CancellationToken);
        var result = service.Process(Create(PetEventKind.Unmute), TestContext.Current.CancellationToken);
        Assert.True(result.State.IsStopped);
        Assert.False(result.State.IsMuted);
        Assert.False(ActionArbiter.Allows(result.State, ActionResource.Audio));
        Assert.False(ActionArbiter.Allows(result.State, ActionResource.Motion));
        Assert.False(ActionArbiter.Allows(result.State, ActionResource.Display));
    }

    private SimulationEvent Create(PetEventKind kind) =>
        new(Guid.NewGuid(), Guid.NewGuid(), _clock.GetUtcNow(), kind, kind == PetEventKind.HeadTouch ? 1 : null);
}
