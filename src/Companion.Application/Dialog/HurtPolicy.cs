using Companion.Domain.Behavior;

namespace Companion.Application.Dialog;

// What hurtful words do to the face. The mood before the words decides, with chance:
// a good mood never cries, a bad one mostly does.
public static class HurtPolicy
{
    public static Emotion Select(int mood, Random random)
    {
        if (random.NextDouble() < Math.Clamp((60 - mood) / 50.0, 0, .9)) return Emotion.Crying;
        return random.NextDouble() < .65 ? Emotion.Angry : Emotion.Offended;
    }
}
