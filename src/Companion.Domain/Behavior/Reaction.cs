namespace Companion.Domain.Behavior;

public enum Emotion
{
    Neutral,
    Happy,
    // Only a reply to hurtful words has these.
    Angry,
    Offended,
    Crying
}

public enum FaceAnimation
{
    Blush,
    Greeting,
    LookAround
}

public sealed record Reaction(Emotion Emotion, FaceAnimation Animation);
