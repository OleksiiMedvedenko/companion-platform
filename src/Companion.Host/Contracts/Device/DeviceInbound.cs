using System.Text;
using System.Text.Json;
using Companion.Host.Device;

namespace Companion.Host.Contracts.Device;

public abstract record DeviceInbound(uint Seq, Guid SessionId);
public sealed record DeviceHello(Guid DeviceId, Guid BootId, string ContractHash) : DeviceInbound(1, Guid.Empty)
{
    // Compiled into the device image. Never means enabled, calibrated or healthy.
    public IReadOnlyList<DeviceCapability> Advertised { get; init; } = [];
}
public sealed record DeviceHeartbeat(uint Seq, Guid SessionId, long UptimeMs, int FreeHeap, int FreePsram)
    : DeviceInbound(Seq, SessionId);
public sealed record DeviceTouch(uint Seq, Guid SessionId, Guid EventId, long UptimeMs) : DeviceInbound(Seq, SessionId);
public sealed record DeviceDisplayAck(DisplayAck Ack) : DeviceInbound(Ack.Seq, Ack.SessionId);
public sealed record DeviceControlAck(uint Seq, Guid SessionId, uint ControlSeq, uint ControlRevision,
    long OutputGeneration, string Result) : DeviceInbound(Seq, SessionId);

// Inbound candidate codec. A decoded message is not authorized by decoding.
public static partial class DeviceInboundReader
{
    public const int MaxBytes = 4096;
    private static readonly UTF8Encoding StrictUtf8 = new(false, true);

    // Capability frames exist only in sessions that negotiated their revision.
    public static bool TryRead(ReadOnlyMemory<byte> bytes, out DeviceInbound? message, bool extended = false)
    {
        DeviceInbound? parsed = null;
        var valid = TryParse(bytes, root => (parsed = Read(root, extended)) is not null);
        message = valid ? parsed : null;
        return valid;
    }

    private static bool TryParse(ReadOnlyMemory<byte> bytes, Func<JsonElement, bool> read)
    {
        if (bytes.Length is 0 or > MaxBytes) return false;
        try
        {
            _ = StrictUtf8.GetCharCount(bytes.Span);
            using var document = JsonDocument.Parse(bytes, new JsonDocumentOptions { MaxDepth = 12 });
            var root = document.RootElement;
            return root.ValueKind == JsonValueKind.Object && Canonical(root) && Number(root, "v", 1, 1) == 1 && read(root);
        }
        catch (Exception error) when (error is JsonException or InvalidOperationException or FormatException or
                                     KeyNotFoundException or DecoderFallbackException)
        {
            return false;
        }
    }

    private static DeviceInbound? Read(JsonElement root, bool extended)
    {
        var seq = (uint)Number(root, "seq", 1, uint.MaxValue);
        var type = String(root, "type");
        if (type == "device.hello")
        {
            Exact(root, "v", "type", "seq", "deviceId", "bootId", "contractHash", "capabilities");
            var hash = Hash(root);
            var advertised = Capabilities(root.GetProperty("capabilities"));
            if (seq != 1 || advertised is null ||
                (advertised.Length > 0 && !GatewaySettings.HasCapabilities(hash)) ||
                (hash == GatewaySettings.FirstCapabilityWireRevision && advertised.Contains(DeviceCapability.IdleMotion))) return null;
            return new DeviceHello(Id(root, "deviceId"), Id(root, "bootId"), hash) { Advertised = advertised };
        }
        var session = Id(root, "sessionId");
        switch (type)
        {
            case "device.heartbeat":
                Exact(root, "v", "type", "seq", "sessionId", "uptimeMs", "freeHeap", "freePsram");
                return new DeviceHeartbeat(seq, session, Number(root, "uptimeMs", 0, DisplayExchange.MaxGeneration),
                    (int)Number(root, "freeHeap", 0, 16777216), (int)Number(root, "freePsram", 0, 8388608));
            case "device.touch":
                Exact(root, "v", "type", "seq", "sessionId", "eventId", "surface", "gesture", "uptimeMs");
                if (String(root, "surface") != "lcd" || String(root, "gesture") != "tap") return null;
                return new DeviceTouch(seq, session, Id(root, "eventId"), Number(root, "uptimeMs", 0, DisplayExchange.MaxGeneration));
            case "device.ack":
                var generation = Number(root, "outputGeneration", 0, DisplayExchange.MaxGeneration);
                var result = String(root, "result");
                if (root.TryGetProperty("controlSeq", out _))
                {
                    Exact(root, "v", "type", "seq", "sessionId", "controlSeq", "controlRevision", "outputGeneration", "result");
                    if (result is not ("applied" or "rejected")) return null;
                    return new DeviceControlAck(seq, session, (uint)Number(root, "controlSeq", 1, uint.MaxValue),
                        (uint)Number(root, "controlRevision", 1, uint.MaxValue), generation, result);
                }
                Exact(root, "v", "type", "seq", "sessionId", "commandId", "correlationId", "outputGeneration", "result");
                if (result is not ("applied" or "rejected" or "expired" or "duplicate")) return null;
                return new DeviceDisplayAck(new(session, seq, Id(root, "commandId"), Id(root, "correlationId"), generation, result));
            default:
                return extended ? ReadExtended(root, type, seq, session) : null;
        }
    }

    private static bool Canonical(JsonElement token)
    {
        switch (token.ValueKind)
        {
            case JsonValueKind.Object:
                var names = new HashSet<string>(StringComparer.Ordinal);
                return token.EnumerateObject().All(p => names.Add(p.Name) && Canonical(p.Value));
            case JsonValueKind.Array:
                return token.EnumerateArray().All(Canonical);
            case JsonValueKind.Number:
                return token.GetRawText().All(c => c is >= '0' and <= '9');
            default:
                return true;
        }
    }

    private static bool IsHex(char c) => c is >= '0' and <= '9' or >= 'a' and <= 'f';
    private static string String(JsonElement root, string name) => root.GetProperty(name).GetString() ?? throw new FormatException();
    private static long Number(JsonElement root, string name, long min, long max) =>
        root.GetProperty(name).TryGetInt64(out var value) && value >= min && value <= max ? value : throw new FormatException();
    private static Guid Id(JsonElement root, string name)
    {
        var text = String(root, name);
        if (!Guid.TryParseExact(text, "D", out var id) || id == Guid.Empty || text != id.ToString("D")) throw new FormatException();
        return id;
    }
    private static void Exact(JsonElement root, params string[] names)
    {
        if (root.EnumerateObject().Count() != names.Length || names.Any(n => !root.TryGetProperty(n, out _)))
            throw new FormatException();
    }
}

// Per-connection host ingress ordering. The transport must supply the principal
// validated by its credential store and generate the fresh session UUID itself.
// This helper never authorizes or dispatches physical output.
public sealed class DeviceIngress
{
    private Guid _session;
    private Guid _previous;
    private uint _last;
    public bool IsOpen => _session != Guid.Empty;

    public bool Open(DeviceHello hello, Guid authenticatedDevice, string expectedHash, Guid newSession)
    {
        if (IsOpen || hello.Seq != 1 || hello.SessionId != Guid.Empty || authenticatedDevice == Guid.Empty || hello.DeviceId != authenticatedDevice ||
            hello.BootId == Guid.Empty || hello.ContractHash != expectedHash || newSession == Guid.Empty || newSession == _previous)
        {
            Close();
            return false;
        }
        _previous = _session = newSession;
        _last = 1;
        return true;
    }

    public bool Admit(DeviceInbound inbound)
    {
        if (!IsOpen || inbound is DeviceHello || inbound.SessionId != _session || _last == uint.MaxValue || inbound.Seq != _last + 1)
        {
            Close();
            return false;
        }
        _last = inbound.Seq;
        return true;
    }

    public void Close() { _session = Guid.Empty; _last = 0; }
}
