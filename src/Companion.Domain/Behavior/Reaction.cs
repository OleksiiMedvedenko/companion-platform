namespace Companion.Domain.Behavior;

public enum Emotion
{
    Neutral,
    Happy
}

public enum FaceAnimation
{
    Blush,
    Greeting,
    LookAround
}

public sealed record Reaction(Emotion Emotion, FaceAnimation Animation);
