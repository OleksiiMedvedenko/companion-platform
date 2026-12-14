using System.Threading.Channels;

namespace Companion.Application.Simulation;

public sealed class SimulationEventQueue
{
    public const int DefaultCapacity = 64;
    public static readonly TimeSpan MaxQueueAge = TimeSpan.FromSeconds(2);

    private readonly SimulationService _service;
    private readonly TimeProvider _clock;
    private readonly Channel<PendingEvent> _channel;
    private int _started;
    private int _closed;

    public SimulationEventQueue(SimulationService service, TimeProvider clock, int capacity = DefaultCapacity)
    {
        _service = service;
        _clock = clock;
        _channel = Channel.CreateBounded<PendingEvent>(new BoundedChannelOptions(capacity)
        {
            SingleReader = true,
            SingleWriter = false,
            FullMode = BoundedChannelFullMode.Wait,
            AllowSynchronousContinuations = false
        });
    }

    public async Task<SimulationResult?> SubmitAsync(SimulationEvent input, CancellationToken cancellationToken)
    {
        ArgumentNullException.ThrowIfNull(input);
        cancellationToken.ThrowIfCancellationRequested();
        if (Volatile.Read(ref _closed) != 0)
        {
            return null;
        }

        if (input.IsControl)
        {
            return _service.Process(input, cancellationToken);
        }

        var pending = new PendingEvent(input, _service.GetState().OutputGeneration,
            _clock.GetTimestamp(), cancellationToken);
        if (!_channel.Writer.TryWrite(pending))
        {
            return null;
        }

        return await pending.Completion.Task.WaitAsync(cancellationToken);
    }

    public void Complete()
    {
        Interlocked.Exchange(ref _closed, 1);
        _channel.Writer.TryComplete();
    }

    public async Task RunAsync(CancellationToken stoppingToken)
    {
        if (Interlocked.Exchange(ref _started, 1) != 0)
        {
            throw new InvalidOperationException("The simulation queue already has a consumer.");
        }

        try
        {
            await foreach (var pending in _channel.Reader.ReadAllAsync(stoppingToken))
            {
                if (stoppingToken.IsCancellationRequested)
                {
                    pending.Completion.TrySetCanceled(stoppingToken);
                    break;
                }

                Process(pending);
            }
        }
        catch (OperationCanceledException) when (stoppingToken.IsCancellationRequested)
        {
        }
        finally
        {
            Complete();
            while (_channel.Reader.TryRead(out var pending))
            {
                pending.Completion.TrySetCanceled(stoppingToken);
            }
        }
    }

    private void Process(PendingEvent pending)
    {
        try
        {
            var expired = _clock.GetElapsedTime(pending.EnqueuedAt) >= MaxQueueAge;
            var result = _service.Process(pending.Input, pending.CancellationToken, pending.Generation, expired);
            pending.Completion.TrySetResult(result);
        }
        catch (OperationCanceledException) when (pending.CancellationToken.IsCancellationRequested)
        {
            pending.Completion.TrySetCanceled(pending.CancellationToken);
        }
        catch (Exception exception)
        {
            pending.Completion.TrySetException(exception);
        }
    }

    private sealed record PendingEvent(
        SimulationEvent Input,
        long Generation,
        long EnqueuedAt,
        CancellationToken CancellationToken)
    {
        public TaskCompletionSource<SimulationResult> Completion { get; } =
            new(TaskCreationOptions.RunContinuationsAsynchronously);
    }
}
