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

    private sealed class FixedRandom : Random
    {
        public int Calls { get; private set; }

        public override double NextDouble()
        {
            Calls++;
            return 0;
        }
    }
}
