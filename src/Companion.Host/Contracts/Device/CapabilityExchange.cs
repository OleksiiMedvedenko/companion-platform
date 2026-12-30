using System.Text.Json.Serialization;

namespace Companion.Host.Contracts.Device;

// Declaration order is the canonical order of device.hello.
public enum DeviceCapability { HeadTouch, Camera, Motion, IdleMotion, Speaker, Microphone }

public sealed record GrantCommand(Guid Id, Guid CorrelationId, DateTimeOffset IssuedAt, long OutputGeneration,
    DeviceCapability Capability, int DurationMs)
{
    public int V => 1;
    public string Type => "gateway.grant";
    public int TtlMs => CapabilityExchange.TtlMs;
}

public sealed record RecoverCommand(Guid Id, Guid CorrelationId, DateTimeOffset IssuedAt, long OutputGeneration,
    DeviceCapability Capability)
{
    public int V => 1;
    public string Type => "gateway.recover";
    public int TtlMs => CapabilityExchange.TtlMs;
}

public sealed record CaptureCommand(Guid Id, Guid CorrelationId, DateTimeOffset IssuedAt, long OutputGeneration,
    Guid GrantId, [property: JsonIgnore] bool View = false)
{
    public int V => 1;
    public string Type => "device.capture";
    public int TtlMs => CapabilityExchange.TtlMs;
    public string Profile => View ? "qvgaJpegView" : "qvgaRgb565";
}

public enum HeadMove { Nod, Shake, Left, Right, Center }

// Named moves only. The device table decides the angle, speed and time.
public sealed record MotionCommand(Guid Id, Guid CorrelationId, DateTimeOffset IssuedAt, long OutputGeneration,
    Guid GrantId, [property: JsonIgnore] HeadMove Move)
{
    public int V => 1;
    public string Type => "device.motion";
    public int TtlMs => CapabilityExchange.TtlMs;
    public string Action => Move switch { HeadMove.Nod => "nod", HeadMove.Shake => "shake", HeadMove.Center => "center", _ => "turn" };
    [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
    public string? Direction => Move switch { HeadMove.Left => "left", HeadMove.Right => "right", _ => null };
    [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
    public string? Amount => Move == HeadMove.Center ? null : "small";
}

// Command is one of the records above. Object keeps its runtime shape on the wire.
public sealed record CapabilityFrame(string Type, Guid SessionId, uint Seq, uint AnchorSeq, int RemainingMs, object Command)
{
    public int V => 1;
}

public sealed record RevokeFrame(Guid SessionId, uint Seq, Guid Id, Guid CorrelationId, DeviceCapability Capability, Guid GrantId)
{
    public int V => 1;
    public string Type => "gateway.revoke";
}

public static class CapabilityExchange
{
    public const int TtlMs = 2000;

    // Yes and no belong to a conversation, so looking around allows them too.
    public static bool IsGesture(HeadMove move) => move is HeadMove.Nod or HeadMove.Shake;

    // Implemented end to end. Everything else is shown but never granted.
    public static bool IsImplemented(DeviceCapability capability) =>
        capability is DeviceCapability.HeadTouch or DeviceCapability.Camera or DeviceCapability.Motion or DeviceCapability.IdleMotion;

    // Mute ends these on the device without a message.
    public static bool EndsOnMute(DeviceCapability capability) => capability is not (DeviceCapability.HeadTouch or DeviceCapability.Camera);

    // A live view ends with its grant, so it asks for more than a photo.
    public const int ViewGrantMs = 300_000;

    public static int GrantMs(DeviceCapability capability) => capability switch
    {
        DeviceCapability.IdleMotion => 3_600_000,
        DeviceCapability.HeadTouch or DeviceCapability.Speaker => 300_000,
        _ => 60_000
    };

    public static string Name(DeviceCapability capability) => capability switch
    {
        DeviceCapability.HeadTouch => "headTouch",
        DeviceCapability.Camera => "camera",
        DeviceCapability.Motion => "motion",
        DeviceCapability.IdleMotion => "idleMotion",
        DeviceCapability.Speaker => "speaker",
        DeviceCapability.Microphone => "microphone",
        _ => throw new ArgumentOutOfRangeException(nameof(capability))
    };

    public static DeviceCapability? Parse(string? name) => name switch
    {
        "headTouch" => DeviceCapability.HeadTouch,
        "camera" => DeviceCapability.Camera,
        "motion" => DeviceCapability.Motion,
        "idleMotion" => DeviceCapability.IdleMotion,
        "speaker" => DeviceCapability.Speaker,
        "microphone" => DeviceCapability.Microphone,
        _ => null
    };

    // Milliseconds left of the original TTL, or null when the command must not be sent.
    public static int? Remaining(DateTimeOffset issuedAt, DateTimeOffset now, TimeSpan elapsed)
    {
        if (elapsed < TimeSpan.Zero || now < issuedAt) return null;
        var left = (int)Math.Floor(TtlMs - Math.Max(elapsed.TotalMilliseconds, (now - issuedAt).TotalMilliseconds));
        return left <= 10 ? null : left;
    }
}
