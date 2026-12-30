using System.Text.Json;
using System.Text.Json.Nodes;
using Companion.Host.Contracts;
using Companion.Host.Contracts.Device;
using Companion.Host.Device;
using Companion.Tests.Support;
using Xunit;

namespace Companion.Tests.Host;

public sealed class CapabilityWireTests
{
    private static readonly string[] Inbound =
        ["hello", "ackApplied", "ackRejected", "endCompleted", "endCanceled", "endFailed", "fault", "headTouch", "state", "mediaHello"];

    [Fact]
    public void HostPinsTheCurrentCandidateRevision()
    {
        Assert.Equal(GatewaySettings.CapabilityWireRevision, CapabilityContract.Revision);
        Assert.True(GatewaySettings.SupportsRevision(CapabilityContract.Revision));
        Assert.False(GatewaySettings.SupportsRevision(new string('0', 64)));
    }

    [Fact]
    public void SharedInboundExamplesAreAccepted()
    {
        foreach (var name in Inbound)
        {
            var frame = CapabilityContract.Frame(name);
            Assert.True(name == "mediaHello" ? CapabilityContract.ReadMedia(frame, out _) : CapabilityContract.Read(frame, out _), name);
        }
        Assert.True(CapabilityContract.Read(CapabilityContract.Frame("helloStage2"), out var hello));
        Assert.Equal([DeviceCapability.HeadTouch, DeviceCapability.Camera, DeviceCapability.Speaker, DeviceCapability.Microphone],
            Assert.IsType<DeviceHello>(hello).Advertised);
        Assert.True(CapabilityContract.Read(CapabilityContract.Frame("helloInert"), out hello));
        Assert.Empty(Assert.IsType<DeviceHello>(hello).Advertised);
    }

    [Fact]
    public void SharedInvalidInboundCasesAreRejected()
    {
        var checkedCases = 0;
        foreach (var item in CapabilityContract.Load("cases.json")["invalid"]!.AsArray())
        {
            var name = item![0]!.GetValue<string>();
            if (!Inbound.Contains(name)) continue;
            var frame = CapabilityContract.Frame(name);
            var path = item[1]!.GetValue<string>().Split('.');
            var target = path.SkipLast(1).Aggregate((JsonNode)frame, (node, part) => node[part]!).AsObject();
            if (item[2] is JsonObject change && change.ContainsKey("$remove")) target.Remove(path[^1]);
            else target[path[^1]] = item[2]?.DeepClone();
            Assert.False(name == "mediaHello" ? CapabilityContract.ReadMedia(frame, out _) : CapabilityContract.Read(frame, out _), item.ToJsonString());
            checkedCases++;
        }
        Assert.True(checkedCases >= 30, $"Only {checkedCases} cases ran");
        foreach (var order in CapabilityContract.Load("cases.json")["helloOrder"]!.AsArray())
        {
            var frame = CapabilityContract.Frame("hello");
            frame["capabilities"] = order!.DeepClone();
            Assert.False(CapabilityContract.Read(frame, out _), order.ToJsonString());
        }
    }

    [Theory]
    [InlineData(GatewaySettings.WireRevision)]
    [InlineData(GatewaySettings.ExpressionWireRevision)]
    [InlineData(GatewaySettings.EffectsWireRevision)]
    public void OlderRevisionsCannotAdvertiseCapabilities(string revision)
    {
        var frame = CapabilityContract.Frame("helloInert");
        frame["contractHash"] = revision;
        Assert.True(CapabilityContract.Read(frame, out _));
        frame["capabilities"] = new JsonArray("lcd", "lcdTouch", "camera");
        Assert.False(CapabilityContract.Read(frame, out _));
    }

    [Fact]
    public void TheRevisionOnTheRobotStillWorksWithoutTheView()
    {
        var frame = CapabilityContract.Frame("hello");
        frame["contractHash"] = GatewaySettings.PreviousCapabilityWireRevision;
        Assert.True(CapabilityContract.Read(frame, out _));
        Assert.True(GatewaySettings.SupportsRevision(GatewaySettings.PreviousCapabilityWireRevision));
        Assert.True(GatewaySettings.HasCapabilities(GatewaySettings.PreviousCapabilityWireRevision));
        Assert.False(GatewaySettings.HasView(GatewaySettings.PreviousCapabilityWireRevision));
        Assert.True(GatewaySettings.HasView(GatewaySettings.CapabilityWireRevision));
        var report = CapabilityContract.Frame("state");
        Assert.True(CapabilityContract.Read(report, out var felt) && felt is DeviceState { Feeling: "enough", Pets: 3 });
        report.Remove("feeling");
        Assert.False(CapabilityContract.Read(report, out _));
        report.Remove("pets");
        Assert.True(CapabilityContract.Read(report, out var plain) && plain is DeviceState { Feeling: "pleased", Pets: 0 });
        var old = JsonSerializer.SerializeToNode(new SceneFrame(Guid.NewGuid(), 4, 1, 0, 0, "pixel", false, "neutral", 0), new JsonSerializerOptions(JsonSerializerDefaults.Web))!.AsObject();
        Assert.Equal(11, old.Count);
        Assert.False(old.ContainsKey("mood") || old.ContainsKey("stickYaw"));
    }

    [Fact]
    public void CapabilityFramesNeedTheNegotiatedRevision()
    {
        foreach (var name in Inbound.Where(name => name is not ("hello" or "mediaHello")))
            Assert.False(CapabilityContract.Read(CapabilityContract.Frame(name), out _, extended: false), name);
    }

    [Fact]
    public void OutboundFramesHaveExactlyTheSharedShape()
    {
        var options = new JsonSerializerOptions();
        SimulationJson.Configure(options);
        var (id, now) = (Guid.NewGuid(), new DateTimeOffset(2026, 12, 26, 12, 0, 0, 123, TimeSpan.Zero));
        var frames = new Dictionary<string, object>
        {
            ["grant"] = new CapabilityFrame("gateway.grant", id, 4, 2, 2000, new GrantCommand(id, id, now, 0, DeviceCapability.Camera, 60_000)),
            ["recover"] = new CapabilityFrame("gateway.recover", id, 4, 2, 2000, new RecoverCommand(id, id, now, 0, DeviceCapability.Camera)),
            ["capture"] = new CapabilityFrame("device.capture", id, 4, 2, 2000, new CaptureCommand(id, id, now, 0, id)),
            ["view"] = new CapabilityFrame("device.capture", id, 4, 2, 2000, new CaptureCommand(id, id, now, 0, id, true)),
            ["nod"] = new CapabilityFrame("device.motion", id, 4, 2, 2000, new MotionCommand(id, id, now, 0, id, HeadMove.Nod)),
            ["shake"] = new CapabilityFrame("device.motion", id, 4, 2, 2000, new MotionCommand(id, id, now, 0, id, HeadMove.Shake)),
            ["scene"] = new SceneFrame(id, 4, 1, 0, 0x63D9FF, "pixel", true, "happy", 4000, new(70, 100, 100)),
            ["turn"] = new CapabilityFrame("device.motion", id, 4, 2, 2000, new MotionCommand(id, id, now, 0, id, HeadMove.Left)),
            ["center"] = new CapabilityFrame("device.motion", id, 4, 2, 2000, new MotionCommand(id, id, now, 0, id, HeadMove.Center)),
            ["revoke"] = new RevokeFrame(id, 4, id, id, DeviceCapability.HeadTouch, id)
        };
        foreach (var (name, frame) in frames)
        {
            var actual = JsonSerializer.SerializeToNode(frame, options)!.AsObject();
            var expected = CapabilityContract.Frame(name);
            Assert.Equal(Names(expected), Names(actual));
            Assert.Equal(expected["type"]!.GetValue<string>(), actual["type"]!.GetValue<string>());
            if (name == "scene") { foreach (var key in new[] { "color", "style", "talking", "pose", "holdMs", "mood", "stickYaw", "stickPitch" }) Assert.Equal(expected[key]!.ToJsonString(), actual[key]!.ToJsonString()); continue; }
            if (expected["command"] is not JsonObject command) { Assert.Equal("headTouch", actual["capability"]!.GetValue<string>()); continue; }
            Assert.Equal(Names(command), Names(actual["command"]!.AsObject()));
            Assert.Equal(command["type"]!.GetValue<string>(), actual["command"]!["type"]!.GetValue<string>());
            if (command["profile"] is { } profile) Assert.Equal(profile.GetValue<string>(), actual["command"]!["profile"]!.GetValue<string>());
            Assert.Equal(2000, actual["command"]!["ttlMs"]!.GetValue<int>());
        }
        static IEnumerable<string> Names(JsonObject value) => value.Select(p => p.Key).Order();
    }

    [Theory]
    [InlineData(0, 2000)]
    [InlineData(1500, 500)]
    [InlineData(1989, 11)]
    [InlineData(1990, null)]
    [InlineData(-1, null)]
    public void TtlUsesTheOriginalIssueTime(int age, int? expected)
    {
        var now = DateTimeOffset.UnixEpoch;
        Assert.Equal(expected, CapabilityExchange.Remaining(now, now.AddMilliseconds(age), TimeSpan.Zero));
        if (age >= 0) Assert.Equal(expected, CapabilityExchange.Remaining(now, now, TimeSpan.FromMilliseconds(age)));
    }
}
