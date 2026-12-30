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
        PetEventKind.Petted => Feel(state, now, 4, Emotion.Happy),
        PetEventKind.Pestered => Feel(state, now, -5, Emotion.Neutral),
        PetEventKind.Hurt => new(state with
        {
            Mood = Math.Max(state.Mood - 15, 0),
            Emotion = Emotion.Neutral,
            LastInteractionAt = now,
            Revision = checked(state.Revision + 1)
        }, null),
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

    // The robot already answered by itself, so there is no reaction.
    private static BehaviorTransition Feel(PetState state, DateTimeOffset now, int mood, Emotion emotion) => new(state with
    {
        Mood = Math.Clamp(state.Mood + mood, 0, 100),
        Boredom = Math.Clamp(state.Boredom - 3, 0, 100),
        Emotion = emotion,
        LastTouchAt = now,
        LastInteractionAt = now,
        Revision = checked(state.Revision + 1)
    }, null);

    // A bad mood is over within a minute, after several insults within three. By chance, counted from the last one.
    public static TimeSpan Grudge(int mood, double sample) =>
        TimeSpan.FromSeconds(mood > 25 ? 20 + 40 * sample : 60 + 120 * sample);

    // A good mood fades one point every few minutes.
    public static readonly TimeSpan MoodStep = TimeSpan.FromMinutes(3);
    public static PetState Settle(PetState state, long steps) => state.Mood == 50 || steps <= 0 ? state : state with
    {
        Mood = state.Mood > 50 ? (int)Math.Max(50, state.Mood - steps) : (int)Math.Min(50, state.Mood + steps),
        Revision = checked(state.Revision + 1)
    };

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
