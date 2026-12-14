using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Tests.Support;
using Xunit;

namespace Companion.Tests.Application;

public sealed class SpontaneousEventTests
{
    [Fact]
    public void IdleCheckUsesInjectedRandomAndDuplicateDoesNotRollAgain()
    {
        var clock = new ManualTimeProvider(new(2026, 12, 14, 12, 0, 0, TimeSpan.Zero));
        var random = new FixedRandom();
        var service = new SimulationService(new(), clock, random);
        service.Process(new(Guid.NewGuid(), Guid.NewGuid(), clock.GetUtcNow(), PetEventKind.HeadTouch, 1), TestContext.Current.CancellationToken);
        clock.Advance(SpontaneousBehaviorPolicy.MinimumIdle);
        var check = new SimulationEvent(Guid.NewGuid(), Guid.NewGuid(), clock.GetUtcNow(), PetEventKind.IdleCheck);
        var result = service.Process(check, TestContext.Current.CancellationToken);
        Assert.Equal(FaceAnimation.LookAround, result.Reaction?.Animation);
        Assert.NotNull(result.Command);
        Assert.Equal(EventOutcome.Duplicate, service.Process(check, TestContext.Current.CancellationToken).Outcome);
        Assert.Equal(1, random.Calls);
    }

    [Theory]
    [InlineData(0.0, true)]
    [InlineData(0.99, false)]
    public void EligibleProbeReportsAppliedWithOptionalCommand(double sample, bool hasCommand)
    {
        var clock = new ManualTimeProvider(new(2026, 12, 14, 12, 0, 0, TimeSpan.Zero));
        var service = new SimulationService(new(), clock, new FixedRandom(sample));
        var token = TestContext.Current.CancellationToken;
        service.Process(new(Guid.NewGuid(), Guid.NewGuid(), clock.GetUtcNow(), PetEventKind.HeadTouch, 1), token);
        var blocked = service.Process(new(Guid.NewGuid(), Guid.NewGuid(), clock.GetUtcNow(), PetEventKind.IdleCheck), token);
        Assert.Equal(EventOutcome.Suppressed, blocked.Outcome);
        Assert.Null(blocked.Command);
        clock.Advance(SpontaneousBehaviorPolicy.MinimumIdle);
        var eligible = service.Process(new(Guid.NewGuid(), Guid.NewGuid(), clock.GetUtcNow(), PetEventKind.IdleCheck), token);
        Assert.Equal(EventOutcome.Applied, eligible.Outcome);
        Assert.Equal(hasCommand, eligible.Command is not null);
        Assert.Equal(hasCommand, eligible.Reaction is not null);
        Assert.Equal(blocked.State.Revision + 1, eligible.State.Revision);
    }

    private sealed class FixedRandom(double sample = 0) : Random
    {
        public int Calls { get; private set; }

        public override double NextDouble()
        {
            Calls++;
            return sample;
        }
    }
}
