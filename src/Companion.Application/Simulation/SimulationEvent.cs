using Companion.Domain.Behavior;

namespace Companion.Application.Simulation;

public sealed record SimulationEvent(
    Guid Id,
    Guid CorrelationId,
    DateTimeOffset Timestamp,
    PetEventKind Kind,
    int? Zone = null)
{
    public bool IsControl => Kind is PetEventKind.Mute or PetEventKind.Unmute
        or PetEventKind.Stop or PetEventKind.Resume;
}
