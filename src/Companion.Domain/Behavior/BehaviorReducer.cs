namespace Companion.Domain.Behavior;

public sealed record BehaviorTransition(PetState State, Reaction? Reaction);

public sealed class BehaviorReducer
{
    public static readonly TimeSpan TouchCooldown = TimeSpan.FromSeconds(2);
    public static readonly TimeSpan GreetingCooldown = TimeSpan.FromSeconds(30);

    // PROVISIONAL until the real head sensor is measured (task 3.2a).
    public static readonly TimeSpan PettingDuration = TimeSpan.FromMilliseconds(700);

    // A short head touch gets a smile, a longer one counts as petting.
    public static PetEventKind ClassifyHeadTouch(TimeSpan held) =>
        held < PettingDuration ? PetEventKind.HeadTap : PetEventKind.HeadTouch;

    public BehaviorTransition Apply(PetState state, PetEventKind kind, DateTimeOffset now, double? randomSample = null) => kind switch
    {
        PetEventKind.HeadTouch => ApplyTouch(state, now, 8, 5, FaceAnimation.Blush),
        PetEventKind.HeadTap => ApplyTouch(state, now, 4, 3, FaceAnimation.Greeting),
        PetEventKind.LcdTap => ApplyTouch(state, now, 3, 2, FaceAnimation.Greeting),
        PetEventKind.DesktopLogin => ApplyLogin(state, now),
        PetEventKind.Mute => SetMute(state, true),
        PetEventKind.Unmute => SetMute(state, false),
        PetEventKind.Stop => SetStop(state, true),
        PetEventKind.Resume => SetStop(state, false),
        PetEventKind.IdleCheck => SpontaneousBehaviorPolicy.Evaluate(state, now,
            randomSample ?? throw new ArgumentNullException(nameof(randomSample))),
        _ => throw new ArgumentOutOfRangeException(nameof(kind), kind, "Unsupported event kind.")
    };

    private static BehaviorTransition SetMute(PetState state, bool muted) =>
        state.IsMuted == muted
            ? new(state, null)
            : new(state with { IsMuted = muted, Revision = checked(state.Revision + 1) }, null);

    private static BehaviorTransition SetStop(PetState state, bool stopped) =>
        state.IsStopped == stopped
            ? new(state, null)
            : new(state with
            {
                IsStopped = stopped,
                Emotion = Emotion.Neutral,
                OutputGeneration = checked(state.OutputGeneration + 1),
                Revision = checked(state.Revision + 1)
            }, null);

    private static BehaviorTransition ApplyTouch(PetState state, DateTimeOffset now, int moodIncrease, int boredomDecrease,
        FaceAnimation animation)
    {
        if (IsCoolingDown(state.LastTouchAt, now, TouchCooldown))
        {
            return new(state, null);
        }

        var updated = state with
        {
            Mood = Math.Clamp(state.Mood + moodIncrease, 0, 100),
            Boredom = Math.Clamp(state.Boredom - boredomDecrease, 0, 100),
            Emotion = Emotion.Happy,
            LastTouchAt = now,
            LastInteractionAt = now,
            Revision = checked(state.Revision + 1)
        };

        return new(updated, new(Emotion.Happy, animation));
    }

    private static BehaviorTransition ApplyLogin(PetState state, DateTimeOffset now)
    {
        if (IsCoolingDown(state.LastGreetingAt, now, GreetingCooldown))
        {
            return new(state, null);
        }

        var updated = state with
        {
            Emotion = Emotion.Happy,
            LastGreetingAt = now,
            LastInteractionAt = now,
            Revision = checked(state.Revision + 1)
        };

        return new(updated, new(Emotion.Happy, FaceAnimation.Greeting));
    }

    private static bool IsCoolingDown(DateTimeOffset? previous, DateTimeOffset now, TimeSpan cooldown) =>
        previous is { } last && now - last < cooldown;
}
