using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;
using Xunit;

namespace Companion.Tests.Application;

public sealed class DialogExpressionPolicyTests
{
    [Theory]
    [InlineData(Emotion.Neutral, "neutral")]
    [InlineData(Emotion.Happy, "happy")]
    [InlineData(Emotion.Angry, "angry")]
    [InlineData(Emotion.Offended, "offended")]
    [InlineData(Emotion.Crying, "crying")]
    [InlineData((Emotion)999, null)]
    public void MapsOnlyKnownCompletedEmotions(Emotion emotion, string? expected)
    {
        var result = Result(DialogOutcome.Completed, emotion);
        Assert.Equal(expected, DialogExpressionPolicy.SelectPose(result));
    }

    [Theory]
    [InlineData(DialogOutcome.Fallback)]
    [InlineData(DialogOutcome.Suppressed)]
    [InlineData(DialogOutcome.Busy)]
    public void NonCompletedRepliesNeverSelectAPose(DialogOutcome outcome) =>
        Assert.Null(DialogExpressionPolicy.SelectPose(Result(outcome, Emotion.Happy)));

    private static DialogResult Result(DialogOutcome outcome, Emotion emotion) =>
        new(Guid.NewGuid(), outcome, "fake", new(DialogLocales.English, LanguageSource.Explicit, null), "Reply", emotion);
}
