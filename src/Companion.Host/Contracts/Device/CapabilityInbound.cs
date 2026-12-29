using System.Text.Json;

namespace Companion.Host.Contracts.Device;

public sealed record DeviceCapabilityAck(uint Seq, Guid SessionId, Guid CommandId, Guid CorrelationId,
    DeviceCapability Capability, long OutputGeneration, string Result, string? Reason) : DeviceInbound(Seq, SessionId);
public sealed record DeviceCapabilityEnd(uint Seq, Guid SessionId, Guid CommandId, Guid CorrelationId,
    DeviceCapability Capability, long OutputGeneration, string Result, string? Reason, int MediaBytes)
    : DeviceInbound(Seq, SessionId);
public sealed record DeviceFault(uint Seq, Guid SessionId, IReadOnlyDictionary<DeviceCapability, string> Faults,
    long UptimeMs) : DeviceInbound(Seq, SessionId);
public sealed record DeviceHeadTouch(uint Seq, Guid SessionId, Guid EventId, Guid GrantId, int Zone, int HeldMs,
    long UptimeMs) : DeviceInbound(Seq, SessionId);
// What the robot really shows and does. Information only, nothing is granted or commanded because of it.
public sealed record DeviceState(uint Seq, Guid SessionId, uint SceneRevision, string Pose, string Source, bool Talking,
    string Rest, string Move, long UptimeMs, string Feeling = "pleased", uint Pets = 0) : DeviceInbound(Seq, SessionId);
public sealed record MediaHello(Guid SessionId, Guid DeviceId, Guid BootId, Guid GrantId, string ContractHash);

public static partial class DeviceInboundReader
{
    private const int MaxMediaBytes = 960_000;

    public static bool TryReadMediaHello(ReadOnlyMemory<byte> bytes, out MediaHello? hello)
    {
        MediaHello? parsed = null;
        var valid = TryParse(bytes, root =>
        {
            Exact(root, "v", "type", "seq", "sessionId", "deviceId", "bootId", "grantId", "contractHash");
            if (String(root, "type") != "media.hello" || Number(root, "seq", 1, 1) != 1) return false;
            parsed = new(Id(root, "sessionId"), Id(root, "deviceId"), Id(root, "bootId"), Id(root, "grantId"), Hash(root));
            return true;
        });
        hello = valid ? parsed : null;
        return valid;
    }

    private static DeviceInbound? ReadExtended(JsonElement root, string type, uint seq, Guid session)
    {
        switch (type)
        {
            case "device.capabilityAck":
            {
                var result = String(root, "result");
                var reason = result == "rejected" ? String(root, "reason") : null;
                if (reason is null)
                    Exact(root, "v", "type", "seq", "sessionId", "commandId", "correlationId", "capability", "outputGeneration", "result");
                else
                    Exact(root, "v", "type", "seq", "sessionId", "commandId", "correlationId", "capability", "outputGeneration", "result", "reason");
                if (result is not ("applied" or "expired" or "duplicate" or "rejected") ||
                    reason is not (null or "unsupported" or "faulted" or "disarmed" or "staleGeneration" or "staleAnchor" or
                        "muted" or "disabled" or "notCalibrated" or "mediaUnavailable" or "busy" or "notActive" or "notFaulted"))
                    return null;
                return new DeviceCapabilityAck(seq, session, Id(root, "commandId"), Id(root, "correlationId"),
                    Capability(String(root, "capability")), Number(root, "outputGeneration", 0, DisplayExchange.MaxGeneration), result, reason);
            }
            case "device.capabilityEnd":
            {
                var result = String(root, "result");
                var reason = result == "completed" ? null : String(root, "reason");
                if (reason is null)
                    Exact(root, "v", "type", "seq", "sessionId", "commandId", "correlationId", "capability", "outputGeneration", "result", "mediaBytes");
                else
                    Exact(root, "v", "type", "seq", "sessionId", "commandId", "correlationId", "capability", "outputGeneration", "result", "reason", "mediaBytes");
                var known = result switch
                {
                    "completed" => true,
                    "canceled" => reason is "stop" or "generation" or "muted" or "revoked" or "grantExpired",
                    "failed" => reason is "hardware" or "timeout" or "noFrame" or "invalidFrame" or "underrun" or "overflow" or "mediaLost",
                    _ => false
                };
                var capability = Capability(String(root, "capability"));
                if (!known || capability is DeviceCapability.HeadTouch or DeviceCapability.IdleMotion) return null;
                return new DeviceCapabilityEnd(seq, session, Id(root, "commandId"), Id(root, "correlationId"), capability,
                    Number(root, "outputGeneration", 0, DisplayExchange.MaxGeneration), result, reason,
                    (int)Number(root, "mediaBytes", 0, MaxMediaBytes));
            }
            case "device.fault":
            {
                Exact(root, "v", "type", "seq", "sessionId", "faults", "uptimeMs");
                var faults = new Dictionary<DeviceCapability, string>();
                foreach (var fault in root.GetProperty("faults").EnumerateObject())
                {
                    var reason = fault.Value.GetString();
                    if (reason is not ("initFailed" or "hardware" or "timeout" or "powerLimit")) return null;
                    faults.Add(Capability(fault.Name), reason);
                }
                return faults.Count == 0 ? null
                    : new DeviceFault(seq, session, faults, Number(root, "uptimeMs", 0, DisplayExchange.MaxGeneration));
            }
            case "device.headTouch":
                Exact(root, "v", "type", "seq", "sessionId", "eventId", "grantId", "zone", "heldMs", "uptimeMs");
                return new DeviceHeadTouch(seq, session, Id(root, "eventId"), Id(root, "grantId"), (int)Number(root, "zone", 1, 3),
                    (int)Number(root, "heldMs", 0, 10_000), Number(root, "uptimeMs", 0, DisplayExchange.MaxGeneration));
            case "device.state":
            {
                // The robot before this revision knows no feelings.
                var feels = root.TryGetProperty("feeling", out _);
                if (feels) Exact(root, "v", "type", "seq", "sessionId", "sceneRevision", "pose", "source", "talking", "rest", "move", "feeling", "pets", "uptimeMs");
                else Exact(root, "v", "type", "seq", "sessionId", "sceneRevision", "pose", "source", "talking", "rest", "move", "uptimeMs");
                var state = new DeviceState(seq, session, (uint)Number(root, "sceneRevision", 0, uint.MaxValue), String(root, "pose"),
                    String(root, "source"), root.GetProperty("talking").GetBoolean(), String(root, "rest"), String(root, "move"),
                    Number(root, "uptimeMs", 0, DisplayExchange.MaxGeneration),
                    feels ? String(root, "feeling") : "pleased", feels ? (uint)Number(root, "pets", 0, uint.MaxValue) : 0);
                return ExpressionExchange.IsPose(state.Pose) && state.Source is "own" or "touch" or "hub" &&
                    state.Rest is "awake" or "resting" or "asleep" &&
                    state.Feeling is "pleased" or "enough" or "annoyed" or "offended" &&
                    state.Move is "none" or "look" or "pet" or "drowsy" or "nod" or "shake" or "turn" or "center" or "steer" ? state : null;
            }
            default:
                return null;
        }
    }

    // Advertised capabilities after lcd and lcdTouch, unique and in canonical order.
    private static DeviceCapability[]? Capabilities(JsonElement list)
    {
        if (list.ValueKind != JsonValueKind.Array || list.GetArrayLength() is < 2 or > 8 ||
            list[0].GetString() != "lcd" || list[1].GetString() != "lcdTouch") return null;
        var optional = list.EnumerateArray().Skip(2).Select(item => Capability(item.GetString())).ToArray();
        for (var index = 1; index < optional.Length; index++)
            if (optional[index] <= optional[index - 1]) return null;
        return optional;
    }

    private static DeviceCapability Capability(string? name) => CapabilityExchange.Parse(name) ?? throw new FormatException();

    private static string Hash(JsonElement root)
    {
        var hash = String(root, "contractHash");
        return hash.Length == 64 && hash.All(IsHex) ? hash : throw new FormatException();
    }
}
