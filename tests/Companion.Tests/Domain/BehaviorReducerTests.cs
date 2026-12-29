using Companion.Domain.Behavior;
using Xunit;

namespace Companion.Tests.Domain;

public sealed class BehaviorReducerTests
{
    private readonly BehaviorReducer _reducer = new();
    private readonly DateTimeOffset _now = new(2026, 12, 13, 12, 0, 0, TimeSpan.Zero);

    [Fact]
    public void PettingReportedByTheRobotMovesTheMoodWithoutAReaction()
    {
        var nice = _reducer.Apply(new(), PetEventKind.Petted, _now);
        var bad = _reducer.Apply(nice.State, PetEventKind.Pestered, _now);
        Assert.Equal((54, 49), (nice.State.Mood, bad.State.Mood));
        Assert.True(nice.Reaction is null && bad.Reaction is null);
        for (var n = 0; n < 30; n++) bad = _reducer.Apply(bad.State, PetEventKind.Pestered, _now);
        Assert.Equal(0, bad.State.Mood);
        Assert.Equal(7, BehaviorReducer.Settle(bad.State, 7).Mood);
        Assert.Equal(50, BehaviorReducer.Settle(bad.State, 1000).Mood);
        Assert.Equal(50, BehaviorReducer.Settle(nice.State, 1000).Mood);
        Assert.Same(bad.State, BehaviorReducer.Settle(bad.State, 0));
    }

    [Fact]
    public void InitialStateIsGuestAndSimulated()
    {
        var state = new PetState();
        Assert.Equal("guest", state.PrivacyMode);
        Assert.Equal("simulated", state.DeviceMode);
        Assert.Equal(Emotion.Neutral, state.Emotion);
        Assert.Equal(0L, state.Revision);
    }

    [Fact]
    public void TouchProducesBlushAndDoesNotMutateInput()
    {
        var initial = new PetState();
        var result = _reducer.Apply(initial, PetEventKind.HeadTouch, _now);

        Assert.Equal(new Reaction(Emotion.Happy, FaceAnimation.Blush), result.Reaction);
        Assert.Equal(58, result.State.Mood);
        Assert.Equal(45, result.State.Boredom);
        Assert.Equal(50, initial.Mood);
        Assert.Equal(1L, result.State.Revision);
        Assert.Equal(_now, result.State.LastInteractionAt);
    }

    [Fact]
    public void LcdTapUsesDistinctScoresAndSharedTouchCooldown()
    {
        var first = _reducer.Apply(new(), PetEventKind.LcdTap, _now);
        Assert.Equal(new Reaction(Emotion.Happy, FaceAnimation.Greeting), first.Reaction);
        Assert.Equal(53, first.State.Mood);
        Assert.Equal(48, first.State.Boredom);
        Assert.Null(_reducer.Apply(first.State, PetEventKind.HeadTouch, _now.AddSeconds(1)).Reaction);
        Assert.NotNull(_reducer.Apply(first.State, PetEventKind.LcdTap, _now.AddSeconds(2)).Reaction);
    }

    [Theory]
    [InlineData(0, PetEventKind.HeadTap, FaceAnimation.Greeting, 54, 47)]
    [InlineData(699, PetEventKind.HeadTap, FaceAnimation.Greeting, 54, 47)]
    [InlineData(700, PetEventKind.HeadTouch, FaceAnimation.Blush, 58, 45)]
    [InlineData(10000, PetEventKind.HeadTouch, FaceAnimation.Blush, 58, 45)]
    public void ShortHeadTouchSmilesAndPettingBlushes(int heldMs, PetEventKind kind, FaceAnimation animation, int mood, int boredom)
    {
        Assert.Equal(kind, BehaviorReducer.ClassifyHeadTouch(TimeSpan.FromMilliseconds(heldMs)));
        var result = _reducer.Apply(new(), kind, _now);
        Assert.Equal(new Reaction(Emotion.Happy, animation), result.Reaction);
        Assert.Equal((mood, boredom), (result.State.Mood, result.State.Boredom));
        Assert.Null(_reducer.Apply(result.State, PetEventKind.LcdTap, _now.AddSeconds(1)).Reaction);
    }

    [Fact]
    public void TouchCooldownSuppressesRepeatedEventsUntilBoundary()
    {
        var first = _reducer.Apply(new(), PetEventKind.HeadTouch, _now);
        var suppressed = _reducer.Apply(first.State, PetEventKind.HeadTouch, _now.AddSeconds(1));
        var accepted = _reducer.Apply(first.State, PetEventKind.HeadTouch, _now.AddSeconds(2));

        Assert.Null(suppressed.Reaction);
        Assert.Same(first.State, suppressed.State);
        Assert.NotNull(accepted.Reaction);
        Assert.Equal(2L, accepted.State.Revision);
    }

    [Fact]
    public void LoginGreetingDoesNotElevateGuestAndHasSeparateCooldown()
    {
        var first = _reducer.Apply(new(), PetEventKind.DesktopLogin, _now);
        var repeat = _reducer.Apply(first.State, PetEventKind.DesktopLogin, _now.AddSeconds(29));
        var touch = _reducer.Apply(first.State, PetEventKind.HeadTouch, _now);
        var later = _reducer.Apply(touch.State, PetEventKind.DesktopLogin, _now.AddSeconds(30));

        Assert.Equal(new Reaction(Emotion.Happy, FaceAnimation.Greeting), first.Reaction);
        Assert.Equal("guest", first.State.PrivacyMode);
        Assert.Null(repeat.Reaction);
        Assert.NotNull(touch.Reaction);
        Assert.NotNull(later.Reaction);
    }

    [Fact]
    public void RepeatedTouchesClampStateScores()
    {
        var state = new PetState();
        for (int i = 0; i < 30; i++)
        {
            state = _reducer.Apply(state, PetEventKind.HeadTouch, _now.AddSeconds(i * 2)).State;
        }

        Assert.Equal(100, state.Mood);
        Assert.Equal(0, state.Boredom);
    }

    [Fact]
    public void UnknownEventIsRejected()
    {
        Assert.Throws<ArgumentOutOfRangeException>(() => _reducer.Apply(new(), (PetEventKind)99, _now));
    }
}
