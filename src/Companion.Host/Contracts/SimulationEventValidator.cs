using System.Globalization;
using System.Text.Json;
using Companion.Application.Simulation;
using Companion.Domain.Behavior;

namespace Companion.Host.Contracts;

public static class SimulationEventValidator
{
    private static readonly string[] TimestampFormats =
    [
        "yyyy-MM-dd'T'HH:mm:ss'Z'",
        "yyyy-MM-dd'T'HH:mm:ss.FFFFFFF'Z'",
        "yyyy-MM-dd'T'HH:mm:sszzz",
        "yyyy-MM-dd'T'HH:mm:ss.FFFFFFFzzz"
    ];

    public static bool TryNormalize(
        SimulationEventRequest request,
        out SimulationEvent? input,
        out Dictionary<string, string[]> errors)
    {
        errors = new(StringComparer.Ordinal);
        input = null;

        if (request.Version != 1)
        {
            errors["v"] = ["Only protocol version 1 is supported."];
        }

        if (request.Id is null || request.Id == Guid.Empty)
        {
            errors["id"] = ["A non-empty event UUID is required."];
        }

        if (request.CorrelationId is null || request.CorrelationId == Guid.Empty)
        {
            errors["correlationId"] = ["A non-empty correlation UUID is required."];
        }

        if (request.Source != "simulator")
        {
            errors["source"] = ["Only the simulator source is accepted."];
        }

        if (!DateTimeOffset.TryParseExact(request.Timestamp, TimestampFormats, CultureInfo.InvariantCulture,
                DateTimeStyles.AssumeUniversal, out var timestamp)
            || timestamp.Offset != TimeSpan.Zero
            || request.Timestamp is null
            || !(request.Timestamp.EndsWith("Z", StringComparison.Ordinal)
                || request.Timestamp.EndsWith("+00:00", StringComparison.Ordinal)))
        {
            errors["ts"] = ["A UTC timestamp is required."];
        }

        PetEventKind kind = default;
        int? zone = null;

        switch (request.Type)
        {
            case "sensor.head_touch":
                kind = PetEventKind.HeadTouch;
                if (TryReadTouch(request.Payload, out int touchZone))
                {
                    zone = touchZone;
                }
                else
                {
                    errors["payload"] = ["Head touch requires zone 1-3 and gesture 'tap'."];
                }
                break;
            case "desktop.login":
            case "simulation.idle_check":
            case "control.mute":
            case "control.unmute":
            case "control.stop":
            case "control.resume":
                kind = request.Type switch
                {
                    "desktop.login" => PetEventKind.DesktopLogin,
                    "simulation.idle_check" => PetEventKind.IdleCheck,
                    "control.mute" => PetEventKind.Mute,
                    "control.unmute" => PetEventKind.Unmute,
                    "control.stop" => PetEventKind.Stop,
                    _ => PetEventKind.Resume
                };
                if (request.Payload.ValueKind != JsonValueKind.Object || request.Payload.EnumerateObject().Any())
                {
                    errors["payload"] = ["This event requires an empty payload object."];
                }
                break;
            default:
                errors["type"] = ["Unsupported simulation event type."];
                break;
        }

        if (errors.Count != 0)
        {
            return false;
        }

        input = new(request.Id.GetValueOrDefault(), request.CorrelationId.GetValueOrDefault(),
            timestamp, kind, zone);
        return true;
    }

    private static bool TryReadTouch(JsonElement payload, out int zone)
    {
        zone = 0;
        return payload.ValueKind == JsonValueKind.Object
            && payload.EnumerateObject().Count() == 2
            && payload.TryGetProperty("zone", out var zoneValue)
            && zoneValue.ValueKind == JsonValueKind.Number
            && zoneValue.TryGetInt32(out zone)
            && zone is >= 1 and <= 3
            && payload.TryGetProperty("gesture", out var gesture)
            && gesture.ValueKind == JsonValueKind.String
            && gesture.GetString() == "tap";
    }
}
