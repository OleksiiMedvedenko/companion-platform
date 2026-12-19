using System.Text.Json;
using Companion.Domain.Behavior;
using Companion.Host.Contracts;
using Xunit;

namespace Companion.Tests.Host;

public sealed class SimulationEventValidatorTests
{
    [Fact]
    public void ValidTouchNormalizesToDomainEvent()
    {
        var request = ValidTouch();
        Assert.True(SimulationEventValidator.TryNormalize(request, out var input, out var errors));
        Assert.Empty(errors);
        Assert.NotNull(input);
        Assert.Equal(PetEventKind.HeadTouch, input.Kind);
        Assert.Equal(1, input.Zone);
        Assert.Equal(request.Id, input.Id);
    }

    [Fact]
    public void PhysicalLcdEventCannotBeInjectedThroughSimulator()
    {
        Assert.False(SimulationEventValidator.TryNormalize(ValidTouch() with
        { Type = "sensor.lcd_touch", Payload = Parse("{}") }, out _, out _));
    }

    [Fact]
    public void LoginAcceptsOnlyAnEmptyObject()
    {
        var request = ValidTouch() with { Type = "desktop.login", Payload = Parse("{}") };
        Assert.True(SimulationEventValidator.TryNormalize(request, out var input, out _));
        Assert.NotNull(input);
        Assert.Equal(PetEventKind.DesktopLogin, input.Kind);
        Assert.Null(input.Zone);
        Assert.False(SimulationEventValidator.TryNormalize(request with { Payload = Parse("{\"owner\":true}") }, out _, out _));
    }

    [Theory]
    [InlineData("null")]
    [InlineData("{}")]
    [InlineData("{\"zone\":0,\"gesture\":\"tap\"}")]
    [InlineData("{\"zone\":4,\"gesture\":\"tap\"}")]
    [InlineData("{\"zone\":\"1\",\"gesture\":\"tap\"}")]
    [InlineData("{\"zone\":1,\"gesture\":\"hold\"}")]
    [InlineData("{\"zone\":1,\"gesture\":\"tap\",\"extra\":true}")]
    public void InvalidTouchPayloadIsRejected(string payload)
    {
        Assert.False(SimulationEventValidator.TryNormalize(ValidTouch() with { Payload = Parse(payload) }, out var input, out var errors));
        Assert.Null(input);
        Assert.Contains("payload", errors.Keys);
    }

    [Fact]
    public void InvalidEnvelopeReportsAllRelevantErrors()
    {
        var request = ValidTouch() with
        {
            Version = 2,
            Id = Guid.Empty,
            CorrelationId = null,
            Source = "physical-device",
            Timestamp = "2026-12-13T12:00:00+01:00",
            Type = "device.move"
        };
        Assert.False(SimulationEventValidator.TryNormalize(request, out var input, out var errors));
        Assert.Null(input);
        Assert.Equal(6, errors.Count);
    }

    [Theory]
    [InlineData("2026-12-13T12:00:00")]
    [InlineData("2026-12-13T12:00:00+01:00")]
    [InlineData("not-a-date")]
    public void TimestampMustBeExplicitlyUtc(string timestamp)
    {
        Assert.False(SimulationEventValidator.TryNormalize(ValidTouch() with { Timestamp = timestamp }, out _, out var errors));
        Assert.Contains("ts", errors.Keys);
    }

    [Theory]
    [InlineData("2026-12-13T12:00:00Z")]
    [InlineData("2026-12-13T12:00:00.123Z")]
    [InlineData("2026-12-13T12:00:00+00:00")]
    public void ExplicitUtcTimestampIsAccepted(string timestamp)
    {
        Assert.True(SimulationEventValidator.TryNormalize(ValidTouch() with { Timestamp = timestamp }, out _, out _));
    }

    [Theory]
    [InlineData("control.mute", PetEventKind.Mute)]
    [InlineData("control.unmute", PetEventKind.Unmute)]
    [InlineData("control.stop", PetEventKind.Stop)]
    [InlineData("control.resume", PetEventKind.Resume)]
    [InlineData("simulation.idle_check", PetEventKind.IdleCheck)]
    public void EmptyPayloadEventsRejectAdditionalFields(string type, PetEventKind expected)
    {
        var request = ValidTouch() with { Type = type, Payload = Parse("{}") };
        Assert.True(SimulationEventValidator.TryNormalize(request, out var input, out _));
        Assert.NotNull(input);
        Assert.Equal(expected, input.Kind);
        Assert.False(SimulationEventValidator.TryNormalize(request with { Payload = Parse("{\"extra\":true}") }, out _, out _));
    }

    private static SimulationEventRequest ValidTouch() => new()
    {
        Version = 1,
        Id = Guid.NewGuid(),
        CorrelationId = Guid.NewGuid(),
        Source = "simulator",
        Type = "sensor.head_touch",
        Timestamp = "2026-12-13T12:00:00Z",
        Payload = Parse("{\"zone\":1,\"gesture\":\"tap\"}")
    };

    private static JsonElement Parse(string json)
    {
        using var document = JsonDocument.Parse(json);
        return document.RootElement.Clone();
    }
}
