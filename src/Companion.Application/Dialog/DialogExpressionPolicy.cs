using Companion.Domain.Behavior;

namespace Companion.Application.Dialog;

// Dialogue supplies an emotion only. Physical admission and session ownership
// remain with the device gateway.
public static class DialogExpressionPolicy
{
    public static string? SelectPose(DialogResult result) =>
        result.Outcome == DialogOutcome.Completed ? result.Emotion switch
        {
            Emotion.Neutral => "neutral",
            Emotion.Happy => "happy",
            Emotion.Angry => "angry",
            Emotion.Offended => "offended",
            Emotion.Crying => "crying",
            _ => null
        } : null;
}
