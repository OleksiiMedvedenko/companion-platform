using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Tests.Support;
using Xunit;

namespace Companion.Tests.Application;

public sealed class SimulationEventQueueTests
{
    private readonly ManualTimeProvider _clock = new(new(2026, 12, 14, 12, 0, 0, TimeSpan.Zero));

    [Fact]
    public async Task FullQueueRejectsNewEventsWithoutConsumingIds()
    {
        var token = TestContext.Current.CancellationToken;
        var service = new SimulationService(new(), _clock);
        var queue = new SimulationEventQueue(service, _clock, 1);
        var first = queue.SubmitAsync(Create(PetEventKind.HeadTouch), token);
        var rejected = Create(PetEventKind.DesktopLogin);
        Assert.Null(await queue.SubmitAsync(rejected, token));
        var worker = queue.RunAsync(token);
        try
        {
            Assert.Equal(EventOutcome.Applied, (await first)?.Outcome);
            Assert.Equal(EventOutcome.Applied, (await queue.SubmitAsync(rejected, token))?.Outcome);
        }
        finally
        {
            queue.Complete();
            await worker;
        }
    }

    [Fact]
    public async Task NormalEventsAreProcessedInAdmissionOrder()
    {
        var token = TestContext.Current.CancellationToken;
        var service = new SimulationService(new(), _clock);
        var queue = new SimulationEventQueue(service, _clock, 2);
        var first = queue.SubmitAsync(Create(PetEventKind.HeadTouch), token);
        var second = queue.SubmitAsync(Create(PetEventKind.DesktopLogin), token);
        queue.Complete();
        await queue.RunAsync(token);
        Assert.Equal(1L, (await first)?.State.Revision);
        Assert.Equal(2L, (await second)?.State.Revision);
    }

    [Fact]
    public async Task StopBypassesFullQueueAndResumeDoesNotReplayOldWork()
    {
        var token = TestContext.Current.CancellationToken;
        var service = new SimulationService(new(), _clock);
        var queue = new SimulationEventQueue(service, _clock, 1);
        var pendingEvent = Create(PetEventKind.HeadTouch);
        var pending = queue.SubmitAsync(pendingEvent, token);
        var stop = await queue.SubmitAsync(Create(PetEventKind.Stop), token);
        Assert.NotNull(stop);
        Assert.True(stop.State.IsStopped);
        var resume = await queue.SubmitAsync(Create(PetEventKind.Resume), token);
        Assert.NotNull(resume);
        Assert.False(resume.State.IsStopped);
        queue.Complete();
        await queue.RunAsync(token);
        Assert.Equal(EventOutcome.Suppressed, (await pending)?.Outcome);
        Assert.Equal(50, service.GetState().Mood);
        Assert.Equal(EventOutcome.Duplicate, service.Process(pendingEvent, token).Outcome);
    }

    [Fact]
    public async Task CancelledQueuedEventDoesNotConsumeId()
    {
        var token = TestContext.Current.CancellationToken;
        var service = new SimulationService(new(), _clock);
        var queue = new SimulationEventQueue(service, _clock, 1);
        using var cancellation = CancellationTokenSource.CreateLinkedTokenSource(token);
        var input = Create(PetEventKind.HeadTouch);
        var pending = queue.SubmitAsync(input, cancellation.Token);
        cancellation.Cancel();
        await Assert.ThrowsAnyAsync<OperationCanceledException>(async () => { await pending; });
        queue.Complete();
        await queue.RunAsync(token);
        Assert.Equal(0L, service.GetState().Revision);
        Assert.Equal(EventOutcome.Applied, service.Process(input, token).Outcome);
    }

    [Fact]
    public async Task ExpiredQueuedEventDoesNotCreateCommand()
    {
        var token = TestContext.Current.CancellationToken;
        var service = new SimulationService(new(), _clock);
        var queue = new SimulationEventQueue(service, _clock, 1);
        var pending = queue.SubmitAsync(Create(PetEventKind.HeadTouch), token);
        _clock.Advance(SimulationEventQueue.MaxQueueAge);
        queue.Complete();
        await queue.RunAsync(token);
        var result = await pending;
        Assert.NotNull(result);
        Assert.Equal(EventOutcome.Suppressed, result.Outcome);
        Assert.Null(result.Command);
        Assert.Equal(0L, result.State.Revision);
    }

    [Fact]
    public async Task ShutdownSettlesPendingRequestsAndRejectsNewWork()
    {
        var token = TestContext.Current.CancellationToken;
        var service = new SimulationService(new(), _clock);
        var queue = new SimulationEventQueue(service, _clock, 1);
        var pending = queue.SubmitAsync(Create(PetEventKind.HeadTouch), token);
        using var shutdown = new CancellationTokenSource();
        shutdown.Cancel();
        await queue.RunAsync(shutdown.Token);
        await Assert.ThrowsAnyAsync<OperationCanceledException>(async () => { await pending; });
        Assert.Null(await queue.SubmitAsync(Create(PetEventKind.Stop), token));
        Assert.Equal(0L, service.GetState().Revision);
    }

    private SimulationEvent Create(PetEventKind kind) =>
        new(Guid.NewGuid(), Guid.NewGuid(), _clock.GetUtcNow(), kind, kind == PetEventKind.HeadTouch ? 1 : null);
}
