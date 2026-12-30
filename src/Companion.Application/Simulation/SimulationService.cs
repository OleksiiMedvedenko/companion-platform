using Companion.Domain.Behavior;

namespace Companion.Application.Simulation;

public sealed class SimulationService(BehaviorReducer reducer, TimeProvider clock, Random? random = null)
{
    public const int ReplayCapacity = 1024;

    private readonly Random _random = random ?? Random.Shared;
    private readonly object _gate = new();
    private readonly Dictionary<Guid, SimulationEvent> _seen = new(ReplayCapacity);
    private readonly Queue<Guid> _order = new(ReplayCapacity);
    private PetState _state = new();
    private long _dialogGeneration;
    private DateTimeOffset? _settledAt;
    private DateTimeOffset _forgivenAt;

    public PetState GetState()
    {
        lock (_gate)
        {
            Settle();
            return _state;
        }
    }

    // Called with _gate held.
    private void Settle()
    {
        var now = clock.GetUtcNow();
        if (_settledAt is not { } last || _state.Mood == 50 || now < last) { _settledAt = now; return; }
        if (_state.Mood < 50)
        {
            var points = now >= _forgivenAt ? 50
                : (long)((50 - _state.Mood) * ((now - last) / (_forgivenAt - last)));
            if (points == 0) return;
            _state = BehaviorReducer.Settle(_state, points);
            _settledAt = now;
            return;
        }
        var steps = (now - last).Ticks / BehaviorReducer.MoodStep.Ticks;
        if (steps == 0) return;
        _state = BehaviorReducer.Settle(_state, steps);
        _settledAt = last + BehaviorReducer.MoodStep * steps;
    }

    public (bool Allowed, long Generation) GetDialogPermission()
    {
        lock (_gate)
        {
            return (ActionArbiter.Allows(_state, ActionResource.Audio), _dialogGeneration);
        }
    }

    public SimulationResult Process(
        SimulationEvent input,
        CancellationToken cancellationToken = default,
        long? expectedGeneration = null,
        bool expired = false)
    {
        ArgumentNullException.ThrowIfNull(input);
        cancellationToken.ThrowIfCancellationRequested();

        lock (_gate)
        {
            cancellationToken.ThrowIfCancellationRequested();
            Settle();

            if (_seen.TryGetValue(input.Id, out var previous))
            {
                return new(input.Id, input.CorrelationId,
                    previous == input ? EventOutcome.Duplicate : EventOutcome.Conflict, _state, null);
            }

            if (!input.IsControl && (expired
                || (expectedGeneration is { } generation && generation != _state.OutputGeneration)
                || !ActionArbiter.Allows(_state, ActionResource.Display)))
            {
                Remember(input);
                return new(input.Id, input.CorrelationId, EventOutcome.Suppressed, _state, null);
            }

            var now = clock.GetUtcNow();
            double? sample = input.Kind == PetEventKind.IdleCheck ? _random.NextDouble() : null;
            var transition = reducer.Apply(_state, input.Kind, now, sample);
            var changed = transition.State != _state;
            var reaction = transition.Reaction;
            var command = reaction is null ? null : new ReactionCommand(
                Guid.NewGuid(), input.CorrelationId, now, transition.State.OutputGeneration, reaction);

            Remember(input);
            if (_state.IsMuted != transition.State.IsMuted || _state.IsStopped != transition.State.IsStopped)
            {
                _dialogGeneration = checked(_dialogGeneration + 1);
            }
            if (input.Kind is PetEventKind.Hurt or PetEventKind.Pestered && transition.State.Mood < 50)
            {
                _forgivenAt = now + BehaviorReducer.Grudge(transition.State.Mood, _random.NextDouble());
                _settledAt = now;
            }
            _state = transition.State;

            return new(input.Id, input.CorrelationId,
                changed ? EventOutcome.Applied : EventOutcome.Suppressed,
                _state, reaction, command);
        }
    }

    private void Remember(SimulationEvent input)
    {
        if (_seen.Count == ReplayCapacity)
        {
            _seen.Remove(_order.Dequeue());
        }

        _seen.Add(input.Id, input);
        _order.Enqueue(input.Id);
    }
}
