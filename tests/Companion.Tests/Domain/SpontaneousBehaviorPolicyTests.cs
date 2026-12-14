using Companion.Domain.Behavior;
using Xunit;

namespace Companion.Tests.Domain;

public sealed class SpontaneousBehaviorPolicyTests
{
    private readonly BehaviorReducer _reducer = new();
    private readonly DateTimeOffset _now = new(2026, 12, 14, 12, 0, 0, TimeSpan.Zero);

    [Fact]
    public void SameEligibleStateCanReactOrRemainQuiet()
    {
        var state = ActiveState();
        var now = _now + SpontaneousBehaviorPolicy.MinimumIdle;
        var reaction = SpontaneousBehaviorPolicy.Evaluate(state, now, 0.01);
        var quiet = SpontaneousBehaviorPolicy.Evaluate(state, now, 0.99);
        Assert.Equal(new Reaction(Emotion.Neutral, FaceAnimation.LookAround), reaction.Reaction);
        Assert.Null(quiet.Reaction);
        Assert.Null(quiet.State.LastSpontaneousAt);
        Assert.Equal(now, quiet.State.LastIdleCheckAt);
        Assert.Equal(now, reaction.State.LastSpontaneousAt);
    }

    [Fact]
    public void InitialAndRecentlyActiveStatesCannotInitiate()
    {
        Assert.Null(SpontaneousBehaviorPolicy.Evaluate(new(), _now, 0).Reaction);
        var state = ActiveState();
        Assert.Same(state, SpontaneousBehaviorPolicy.Evaluate(state, _now.AddSeconds(59), 0).State);
    }

    [Fact]
    public void FailedRollCannotBeRetriedUntilMinimumCheckInterval()
    {
        var now = _now + SpontaneousBehaviorPolicy.MinimumIdle;
        var quiet = SpontaneousBehaviorPolicy.Evaluate(ActiveState(), now, 0.99);
        Assert.Same(quiet.State, SpontaneousBehaviorPolicy.Evaluate(quiet.State, now.AddSeconds(29), 0).State);
        Assert.NotNull(SpontaneousBehaviorPolicy.Evaluate(quiet.State, now.AddSeconds(30), 0).Reaction);
    }

    [Fact]
    public void CooldownExpiryDoesNotGuaranteeReaction()
    {
        var now = _now + SpontaneousBehaviorPolicy.MinimumIdle;
        var first = SpontaneousBehaviorPolicy.Evaluate(ActiveState(), now, 0);
        Assert.Same(first.State, SpontaneousBehaviorPolicy.Evaluate(first.State, now.AddMinutes(14), 0).State);
        Assert.Null(SpontaneousBehaviorPolicy.Evaluate(first.State, now.AddMinutes(15), 0.99).Reaction);
    }

    [Fact]
    public void BoredomInfluencesProbability()
    {
        var state = ActiveState();
        var lessBored = state;
        for (var index = 1; index <= 9; index++)
        {
            lessBored = _reducer.Apply(lessBored, PetEventKind.HeadTouch, _now.AddSeconds(index * 2)).State;
        }
        var now = _now.AddMinutes(2);
        Assert.NotNull(SpontaneousBehaviorPolicy.Evaluate(state, now, 0.1).Reaction);
        Assert.Null(SpontaneousBehaviorPolicy.Evaluate(lessBored, now, 0.1).Reaction);
    }

    [Theory]
    [InlineData(PetEventKind.Mute)]
    [InlineData(PetEventKind.Stop)]
    public void ControlPolicyAlwaysOverridesChance(PetEventKind control)
    {
        var state = _reducer.Apply(ActiveState(), control, _now).State;
        Assert.Same(state, SpontaneousBehaviorPolicy.Evaluate(state, _now.AddHours(1), 0).State);
    }

    [Theory]
    [InlineData(-0.1)]
    [InlineData(1.0)]
    [InlineData(double.NaN)]
    public void InvalidRandomSampleIsRejected(double sample)
    {
        Assert.Throws<ArgumentOutOfRangeException>(() => SpontaneousBehaviorPolicy.Evaluate(ActiveState(), _now, sample));
    }

    private PetState ActiveState() => _reducer.Apply(new(), PetEventKind.HeadTouch, _now).State;
}
