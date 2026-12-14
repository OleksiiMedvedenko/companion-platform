namespace Companion.Domain.Behavior;

public sealed record PetState
{
    public int Mood { get; internal init; } = 50;
    public int Boredom { get; internal init; } = 50;
    public Emotion Emotion { get; internal init; } = Emotion.Neutral;
    public DateTimeOffset? LastTouchAt { get; internal init; }
    public DateTimeOffset? LastGreetingAt { get; internal init; }
    public DateTimeOffset? LastInteractionAt { get; internal init; }
    public DateTimeOffset? LastIdleCheckAt { get; internal init; }
    public DateTimeOffset? LastSpontaneousAt { get; internal init; }
    public long Revision { get; internal init; }
    public bool IsMuted { get; internal init; }
    public bool IsStopped { get; internal init; }
    public long OutputGeneration { get; internal init; }
    public string PrivacyMode => "guest";
    public string DeviceMode => "simulated";
}
