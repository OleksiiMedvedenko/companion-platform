using Companion.Host.Contracts.Device;
using Companion.Host.Device;
using Companion.Tests.Support;
using Xunit;

namespace Companion.Tests.Host;

public sealed class SceneSessionTests
{
    private readonly ManualTimeProvider _clock = new(new(2026, 12, 28, 12, 0, 0, TimeSpan.Zero));
    private void Wait(int milliseconds) => _clock.Advance(TimeSpan.FromMilliseconds(milliseconds));

    [Fact]
    public void NothingIsSentBeforeAChoice()
    {
        var scene = new SceneSession(Guid.NewGuid(), null, _clock);
        scene.Quiet();
        Assert.Null(scene.Next(3, 0));
    }

    [Fact]
    public void ANewSessionGetsTheChosenLookAndOnlyTheNewestChange()
    {
        var scene = new SceneSession(Guid.NewGuid(), new(0xFF9AC6, "soft"), _clock);
        var first = scene.Next(3, 7)!;
        Assert.Equal((1u, 7L, 0xFF9AC6, "soft", false, "neutral", 0),
            (first.SceneRevision, first.OutputGeneration, first.Color, first.Style, first.Talking, first.Pose, first.HoldMs));
        scene.Wear(new(1, "pixel"));
        Assert.Null(scene.Next(4, 7)); // too soon
        scene.Wear(new(2, "pixel"));
        Wait(100);
        var second = scene.Next(4, 7)!;
        Assert.Equal((2u, 2), (second.SceneRevision, second.Color));
        scene.Wear(new(2, "pixel"));
        Wait(100);
        Assert.Null(scene.Next(5, 7));
    }

    [Fact]
    public void TheMouthStopsWithoutARepeat()
    {
        var scene = new SceneSession(Guid.NewGuid(), null, _clock);
        scene.Talk("happy");
        var talk = scene.Next(3, 0)!;
        Assert.Equal((true, "happy", 4000, 0x63D9FF), (talk.Talking, talk.Pose, talk.HoldMs, talk.Color));
        Wait(1500);
        Assert.Null(scene.Next(4, 0));
        scene.Talk("happy");
        Assert.Equal(4000, scene.Next(4, 0)!.HoldMs);
        Wait(3999);
        Assert.Null(scene.Next(5, 0));
        Wait(1);
        var quiet = scene.Next(5, 0)!;
        Assert.Equal((false, "neutral", 0), (quiet.Talking, quiet.Pose, quiet.HoldMs));
        Wait(5000);
        Assert.Null(scene.Next(6, 0));
    }

    [Theory]
    [InlineData("pixel/63D9FF", 0x63D9FF)]
    [InlineData("soft/000000", 0)]
    [InlineData("soft/63d9ff", null)]
    [InlineData("round/63D9FF", null)]
    [InlineData("pixel/63D9F", null)]
    [InlineData("pixel/63D9FF/", null)]
    [InlineData("pixel", null)]
    public void OnlyExactLooksAreAccepted(string text, int? color) => Assert.Equal(color, FaceLook.Parse(text)?.Color);
}
