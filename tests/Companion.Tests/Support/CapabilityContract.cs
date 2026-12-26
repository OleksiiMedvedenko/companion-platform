using System.Text;
using System.Text.Json.Nodes;
using Companion.Host.Contracts.Device;
using Companion.Host.Device;

namespace Companion.Tests.Support;

// The shared contract fixtures, with the candidate hash in place of the all-zero one.
internal static class CapabilityContract
{
    private static readonly string Folder = Path.Combine(AppContext.BaseDirectory, "contract");

    internal static JsonNode Load(string name) => JsonNode.Parse(File.ReadAllText(Path.Combine(Folder, name)))!;
    internal static string Revision => File.ReadLines(Path.Combine(Folder, "REVISION.sha256")).First();

    internal static JsonObject Frame(string name)
    {
        var frame = Load("frames.json")[name]!.DeepClone().AsObject();
        if (frame.ContainsKey("contractHash")) frame["contractHash"] = GatewaySettings.CapabilityWireRevision;
        return frame;
    }

    internal static bool Read(JsonNode frame, out DeviceInbound? message, bool extended = true) =>
        DeviceInboundReader.TryRead(Encoding.UTF8.GetBytes(frame.ToJsonString()), out message, extended);

    internal static bool ReadMedia(JsonNode frame, out MediaHello? hello) =>
        DeviceInboundReader.TryReadMediaHello(Encoding.UTF8.GetBytes(frame.ToJsonString()), out hello);

    internal static byte[] Chunk(byte kind, uint index, Guid id, int length, bool final, byte fill = 0)
    {
        var message = new byte[24 + length];
        message[0] = 1;
        message[1] = kind;
        message[2] = final ? (byte)1 : (byte)0;
        System.Buffers.Binary.BinaryPrimitives.WriteUInt32BigEndian(message.AsSpan(4), index);
        id.TryWriteBytes(message.AsSpan(8), bigEndian: true, out _);
        message.AsSpan(24).Fill(fill);
        return message;
    }
}
