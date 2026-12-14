namespace Companion.Domain.Behavior;

public enum ActionResource
{
    Display,
    Audio,
    Motion
}

public static class ActionArbiter
{
    public static bool Allows(PetState state, ActionResource resource) => resource switch
    {
        ActionResource.Display => !state.IsStopped,
        ActionResource.Audio or ActionResource.Motion => !state.IsStopped && !state.IsMuted,
        _ => false
    };
}
