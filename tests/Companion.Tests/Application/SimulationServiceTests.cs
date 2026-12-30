using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Tests.Support;
using Xunit;

namespace Companion.Tests.Application;

public sealed class SimulationServiceTests
{
    private readonly ManualTimeProvider _clock = new(new(2026, 12, 13, 12, 0, 0, TimeSpan.Zero));

    [Fact]
    public void SuppressedPhysicalTapCannotBeReplayedAfterArm()
    {
        var service = new SimulationService(new(), _clock);
        var input = new SimulationEvent(Guid.NewGuid(), Guid.NewGuid(), _clock.GetUtcNow(), PetEventKind.LcdTap);
        var denied = service.Process(input, TestContext.Current.CancellationToken, expectedGeneration: 0, expired: true);
        Assert.Equal(EventOutcome.Suppressed, denied.Outcome);
        Assert.Equal(0L, denied.State.Revision);
        _clock.Advance(TimeSpan.FromSeconds(3));
        Assert.Equal(EventOutcome.Duplicate, service.Process(input, TestContext.Current.CancellationToken, expectedGeneration: 0).Outcome);
        Assert.Equal(0L, service.GetState().Revision);
    }

    [Fact]
    public void DuplicateDoesNotRepeatReactionAfterCooldown()
    {
        var service = new SimulationService(new(), _clock);
        var input = CreateTouch();
        var first = service.Process(input, TestContext.Current.CancellationToken);
        _clock.Advance(TimeSpan.FromSeconds(5));
        var repeat = service.Process(input, TestContext.Current.CancellationToken);

        Assert.Equal(EventOutcome.Applied, first.Outcome);
        Assert.Equal(EventOutcome.Duplicate, repeat.Outcome);
        Assert.Null(repeat.Reaction);
        Assert.Equal(first.State, repeat.State);
        Assert.Equal(input.CorrelationId, repeat.CorrelationId);
    }

    [Fact]
    public void ReusedIdWithDifferentPayloadIsAConflict()
    {
        var service = new SimulationService(new(), _clock);
        var input = CreateTouch();
        var first = service.Process(input, TestContext.Current.CancellationToken);
        var conflict = service.Process(input with { Zone = 2 }, TestContext.Current.CancellationToken);

        Assert.Equal(EventOutcome.Conflict, conflict.Outcome);
        Assert.Null(conflict.Reaction);
        Assert.Equal(first.State, service.GetState());
    }

    [Fact]
    public void CooldownUsesHostClockInsteadOfCallerTimestamp()
    {
        var service = new SimulationService(new(), _clock);
        var input = CreateTouch();
        service.Process(input, TestContext.Current.CancellationToken);
        var future = CreateTouch() with { Timestamp = _clock.GetUtcNow().AddDays(1) };

        Assert.Equal(EventOutcome.Suppressed, service.Process(future, TestContext.Current.CancellationToken).Outcome);
        _clock.Advance(TimeSpan.FromSeconds(2));
        Assert.Equal(EventOutcome.Applied, service.Process(CreateTouch(), TestContext.Current.CancellationToken).Outcome);
    }

    [Fact]
    public void SuppressedEventsAreAlsoDeduplicated()
    {
        var service = new SimulationService(new(), _clock);
        service.Process(CreateTouch(), TestContext.Current.CancellationToken);
        var input = CreateTouch();
        Assert.Equal(EventOutcome.Suppressed, service.Process(input, TestContext.Current.CancellationToken).Outcome);
        _clock.Advance(TimeSpan.FromSeconds(3));
        Assert.Equal(EventOutcome.Duplicate, service.Process(input, TestContext.Current.CancellationToken).Outcome);
    }

    [Fact]
    public async Task ConcurrentDuplicateRequestsApplyOnlyOnce()
    {
        var service = new SimulationService(new(), _clock);
        var input = CreateTouch();
        var tasks = Enumerable.Range(0, 32).Select(_ => Task.Run(() => service.Process(input, TestContext.Current.CancellationToken), TestContext.Current.CancellationToken));
        var results = await Task.WhenAll(tasks);

        Assert.Single(results, x => x.Outcome == EventOutcome.Applied);
        Assert.Equal(31, results.Count(x => x.Outcome == EventOutcome.Duplicate));
        Assert.Equal(1L, service.GetState().Revision);
    }

    [Fact]
    public void ReplayWindowEvictsOldestEntryWhenFull()
    {
        var service = new SimulationService(new(), _clock);
        var first = CreateTouch();
        service.Process(first, TestContext.Current.CancellationToken);
        for (int i = 0; i < SimulationService.ReplayCapacity; i++)
        {
            service.Process(CreateTouch(), TestContext.Current.CancellationToken);
        }

        _clock.Advance(TimeSpan.FromSeconds(2));
        Assert.Equal(EventOutcome.Applied, service.Process(first, TestContext.Current.CancellationToken).Outcome);
    }

    [Fact]
    public void CancelledEventDoesNotChangeStateOrConsumeId()
    {
        var service = new SimulationService(new(), _clock);
        using var cancellation = new CancellationTokenSource();
        cancellation.Cancel();
        var input = CreateTouch();

        Assert.Throws<OperationCanceledException>(() => service.Process(input, cancellation.Token));
        Assert.Equal(0L, service.GetState().Revision);
        Assert.Equal(EventOutcome.Applied, service.Process(input, TestContext.Current.CancellationToken).Outcome);
    }

    [Theory]
    [InlineData(PetEventKind.Hurt, 1, 20, 61)]
    [InlineData(PetEventKind.Hurt, 2, 60, 181)]
    [InlineData(PetEventKind.Hurt, 9, 60, 181)]
    [InlineData(PetEventKind.Pestered, 3, 20, 61)]
    [InlineData(PetEventKind.Pestered, 20, 60, 181)]
    public void ABadMoodIsSoonOverAndNeverLastsTheSame(PetEventKind kind, int times, int least, int most)
    {
        var lasted = new HashSet<int>();
        for (var seed = 0; seed < 40; seed++)
        {
            var service = new SimulationService(new(), _clock, new Random(seed));
            for (var i = 0; i < times; i++)
            {
                service.Process(new(Guid.NewGuid(), Guid.NewGuid(), _clock.GetUtcNow(), kind), TestContext.Current.CancellationToken);
                _clock.Advance(TimeSpan.FromSeconds(1));
            }
            var seconds = 1;
            for (var mood = service.GetState().Mood; mood < 50; seconds++)
            {
                _clock.Advance(TimeSpan.FromSeconds(1));
                Assert.InRange(service.GetState().Mood, mood, 50);
                mood = service.GetState().Mood;
            }
            Assert.InRange(seconds, least, most);
            lasted.Add(seconds);
        }
        Assert.True(lasted.Count > 10);
    }

    [Fact]
    public void AGoodMoodStillFadesSlowly()
    {
        var service = new SimulationService(new(), _clock);
        service.Process(new(Guid.NewGuid(), Guid.NewGuid(), _clock.GetUtcNow(), PetEventKind.Petted), TestContext.Current.CancellationToken);
        _clock.Advance(TimeSpan.FromMinutes(6));
        Assert.Equal(52, service.GetState().Mood);
    }

    private SimulationEvent CreateTouch() => new(Guid.NewGuid(), Guid.NewGuid(), _clock.GetUtcNow(), PetEventKind.HeadTouch, 1);
}
