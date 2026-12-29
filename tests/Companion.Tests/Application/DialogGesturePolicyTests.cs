using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;
using Xunit;

namespace Companion.Tests.Application;

public sealed class DialogGesturePolicyTests
{
    [Theory]
    [InlineData("uk-UA", "Так, звісно!", true)]
    [InlineData("uk-UA", "Ні.", false)]
    [InlineData("uk-UA", "Ні — я ще не сплю.", false)]
    [InlineData("uk-UA", "Такий день", null)]
    [InlineData("uk-UA", "Так багато зірок", null)]
    [InlineData("pl-PL", "Tak!", true)]
    [InlineData("pl-PL", "Nie, dziękuję.", false)]
    [InlineData("pl-PL", "Nie śpię.", null)]
    [InlineData("pl-PL", "No, dobrze.", null)]
    [InlineData("en-US", " Yes", true)]
    [InlineData("en-US", "No, thanks.", false)]
    [InlineData("en-US", "No matter what.", null)]
    [InlineData("en-US", "Nobody.", null)]
    public void OnlyAPlainAnswerIsAGesture(string locale, string text, bool? expected) =>
        Assert.Equal(expected, DialogGesturePolicy.Select(Result(locale, text)));

    [Fact]
    public void NonCompletedRepliesHaveNoGesture()
    {
        Assert.Null(DialogGesturePolicy.Select(Result("en-US", "Yes.") with { Outcome = DialogOutcome.Fallback }));
        Assert.Null(DialogGesturePolicy.Select(Result("en-US", "Yes.") with { Text = null }));
    }

    [Fact]
    public void AHurtReplyHasNoGesture() =>
        Assert.Null(DialogGesturePolicy.Select(Result("en-US", "No.") with { Emotion = Emotion.Crying }));

    private static DialogResult Result(string locale, string text) =>
        new(Guid.NewGuid(), DialogOutcome.Completed, "fake", new(locale, LanguageSource.Explicit, null), text, Emotion.Neutral);
}
