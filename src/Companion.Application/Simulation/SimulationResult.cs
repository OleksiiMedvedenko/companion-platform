using Companion.Domain.Behavior;

namespace Companion.Application.Simulation;

public enum EventOutcome
{
    Applied,
    Suppressed,
    Duplicate,
    Conflict
}

public sealed record SimulationResult(
    Guid EventId,
    Guid CorrelationId,
    EventOutcome Outcome,
    PetState State,
    Reaction? Reaction,
    ReactionCommand? Command = null);
