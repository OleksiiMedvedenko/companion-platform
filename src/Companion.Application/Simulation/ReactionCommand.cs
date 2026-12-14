using Companion.Domain.Behavior;

namespace Companion.Application.Simulation;

public sealed record ReactionCommand(
    Guid Id,
    Guid CorrelationId,
    DateTimeOffset IssuedAt,
    long OutputGeneration,
    Reaction Payload)
{
    public const int LifetimeMilliseconds = 2000;

    public int V => 1;
    public string Type => "device.reaction";
    public int TtlMs => LifetimeMilliseconds;

    public bool IsExecutable(PetState state, DateTimeOffset now) =>
        now >= IssuedAt
        && now - IssuedAt < TimeSpan.FromMilliseconds(TtlMs)
        && state.OutputGeneration == OutputGeneration
        && ActionArbiter.Allows(state, ActionResource.Display);
}
