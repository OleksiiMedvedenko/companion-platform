namespace Companion.Domain.Behavior;

public static class SpontaneousBehaviorPolicy
{
    public static readonly TimeSpan MinimumIdle = TimeSpan.FromMinutes(1);
    public static readonly TimeSpan MinimumCheckInterval = TimeSpan.FromSeconds(30);
    public static readonly TimeSpan ReactionCooldown = TimeSpan.FromMinutes(15);

    public static BehaviorTransition Evaluate(PetState state, DateTimeOffset now, double sample)
    {
        if (!double.IsFinite(sample) || sample < 0 || sample >= 1)
        {
            throw new ArgumentOutOfRangeException(nameof(sample));
        }

        if (state.IsMuted || !ActionArbiter.Allows(state, ActionResource.Display)
            || state.LastInteractionAt is not { } lastInteraction || now - lastInteraction < MinimumIdle
            || (state.LastIdleCheckAt is { } lastCheck && now - lastCheck < MinimumCheckInterval)
            || (state.LastSpontaneousAt is { } lastReaction && now - lastReaction < ReactionCooldown))
        {
            return new(state, null);
        }

        var evaluated = state with { LastIdleCheckAt = now, Revision = checked(state.Revision + 1) };
        var probability = 0.05 + 0.15 * state.Boredom / 100.0;
        if (sample >= probability)
        {
            return new(evaluated, null);
        }

        return new(evaluated with { LastSpontaneousAt = now, Emotion = Emotion.Neutral },
            new(Emotion.Neutral, FaceAnimation.LookAround));
    }
}
