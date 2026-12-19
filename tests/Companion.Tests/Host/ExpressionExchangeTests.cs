using Companion.Domain.Behavior;
using Companion.Host.Contracts.Device;
using Companion.Host.Device;
using Xunit;

namespace Companion.Tests.Host;

public sealed class ExpressionExchangeTests
{
    private static readonly DateTimeOffset Now = new(2026, 12, 19, 12, 0, 0, TimeSpan.Zero);

    private static ExpressionCommand Command(string pose) => new(Guid.NewGuid(), Guid.NewGuid(), Now, 0, pose);

    [Theory]
    [InlineData("neutral")]
    [InlineData("happy")]
    [InlineData("affection")]
    [InlineData("sad")]
    [InlineData("angry")]
    [InlineData("sleepy")]
    [InlineData("surprised")]
    [InlineData("curious")]
    [InlineData("shy")]
    [InlineData("wink")]
    [InlineData("skeptical")]
    [InlineData("thinking")]
    public void AllowedPosePreservesOriginalCommandAndDeadline(string pose)
    {
        var command = Command(pose);
        var frame = ExpressionExchange.Prepare(command, new PetState(), Now.AddMilliseconds(120),
            TimeSpan.FromMilliseconds(150), Guid.NewGuid(), 3, 2, true, true);
        Assert.NotNull(frame);
        Assert.Equal(1850, frame.RemainingMs);
        Assert.Equal(command, frame.Command);
        Assert.Equal("device.expression", frame.Type);
    }

    [Theory]
    [InlineData("Happy")]
    [InlineData("servo")]
    [InlineData("")]
    public void UnknownPoseRejected(string pose) =>
        Assert.Null(ExpressionExchange.Prepare(Command(pose), new PetState(), Now, TimeSpan.Zero, Guid.NewGuid(), 2, 1, true, true));

    [Fact]
    public void LegacyDisarmStopGenerationAndExpiryFailClosed()
    {
        var command = Command("happy");
        var id = Guid.NewGuid();
        var state = new PetState();
        var reducer = new BehaviorReducer();
        var stopped = reducer.Apply(state, PetEventKind.Stop, Now).State;
        var resumed = reducer.Apply(stopped, PetEventKind.Resume, Now).State;
        Assert.Null(ExpressionExchange.Prepare(command, state, Now, TimeSpan.Zero, id, 2, 1, false, true));
        Assert.Null(ExpressionExchange.Prepare(command, state, Now, TimeSpan.Zero, id, 2, 1, true, false));
        Assert.Null(ExpressionExchange.Prepare(command, stopped, Now, TimeSpan.Zero, id, 2, 1, true, true));
        Assert.Null(ExpressionExchange.Prepare(command, resumed, Now, TimeSpan.Zero, id, 2, 1, true, true));
        Assert.Null(ExpressionExchange.Prepare(command, state, Now.AddMilliseconds(1990), TimeSpan.Zero, id, 2, 1, true, true));
        Assert.Null(ExpressionExchange.Prepare(command, state, Now, TimeSpan.FromSeconds(2), id, 2, 1, true, true));
    }

    [Fact]
    public void LongAuditionDoesNotExtendAdmission()
    {
        var command = Command("sad") with { TtlMs = 5000 };
        var id = Guid.NewGuid();
        var state = new PetState();
        var frame = ExpressionExchange.Prepare(command, state, Now.AddMilliseconds(120), TimeSpan.FromMilliseconds(150), id, 2, 1, true, true);
        Assert.NotNull(frame);
        Assert.Equal(4850, frame.RemainingMs);
        Assert.Null(ExpressionExchange.Prepare(command, state, Now.AddMilliseconds(1990), TimeSpan.Zero, id, 2, 1, true, true));
        Assert.Null(ExpressionExchange.Prepare(command with { TtlMs = 10000 }, state, Now, TimeSpan.Zero, id, 2, 1, true, true));
    }

    [Fact]
    public void OnlyExactApprovedRevisionsAreAllowed()
    {
        Assert.True(GatewaySettings.SupportsRevision(GatewaySettings.WireRevision));
        Assert.True(GatewaySettings.SupportsRevision(GatewaySettings.ExpressionWireRevision));
        Assert.True(GatewaySettings.SupportsRevision(GatewaySettings.EffectsWireRevision));
        Assert.False(GatewaySettings.SupportsRevision(GatewaySettings.ExpressionWireRevision.ToUpperInvariant()));
        Assert.False(GatewaySettings.SupportsRevision(new string('a', 64)));
    }
}
