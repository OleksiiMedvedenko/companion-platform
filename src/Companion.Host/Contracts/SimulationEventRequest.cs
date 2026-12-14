using System.Text.Json;
using System.Text.Json.Serialization;

namespace Companion.Host.Contracts;

public sealed record SimulationEventRequest
{
    [JsonPropertyName("v")]
    public int Version { get; init; }

    public Guid? Id { get; init; }
    public string? Type { get; init; }
    public string? Source { get; init; }

    [JsonPropertyName("ts")]
    public string? Timestamp { get; init; }

    public Guid? CorrelationId { get; init; }
    public JsonElement Payload { get; init; }
}
