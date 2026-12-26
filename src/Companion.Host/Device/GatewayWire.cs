using System.Net.WebSockets;
using System.Text.Json;
using Companion.Host.Contracts;
using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

internal static class GatewayWire
{
    private static readonly JsonSerializerOptions Json = CreateJson();
    private static JsonSerializerOptions CreateJson()
    {
        var options = new JsonSerializerOptions();
        SimulationJson.Configure(options);
        return options;
    }

    internal static async Task<DeviceInbound?> Receive(WebSocket socket, CancellationToken token, bool extended = false)
    {
        // One fixed reassembly buffer plus one byte to detect oversize messages.
        var bytes = new byte[DeviceInboundReader.MaxBytes + 1];
        if (await ReceiveInto(socket, bytes, WebSocketMessageType.Text, token) is not { } used) return null;
        if (!DeviceInboundReader.TryRead(bytes.AsMemory(0, used), out var message, extended))
            throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
        return message;
    }

    // Length of one complete message, or null when the peer closed.
    internal static async Task<int?> ReceiveInto(WebSocket socket, byte[] bytes, WebSocketMessageType expected, CancellationToken token)
    {
        var used = 0;
        while (true)
        {
            var result = await socket.ReceiveAsync(bytes.AsMemory(used), token);
            if (result.MessageType == WebSocketMessageType.Close) return null;
            if (result.MessageType != expected) throw new DeviceProtocolException(WebSocketCloseStatus.InvalidMessageType);
            used += result.Count;
            if (used > DeviceInboundReader.MaxBytes) throw new DeviceProtocolException(WebSocketCloseStatus.MessageTooBig);
            if (result.EndOfMessage) return used;
        }
    }

    internal static async Task Send(WebSocket socket, object frame, CancellationToken token)
    {
        var bytes = JsonSerializer.SerializeToUtf8Bytes(frame, Json);
        if (bytes.Length > DeviceInboundReader.MaxBytes) throw new DeviceProtocolException(WebSocketCloseStatus.MessageTooBig);
        using var budget = CancellationTokenSource.CreateLinkedTokenSource(token);
        budget.CancelAfter(TimeSpan.FromMilliseconds(500));
        await socket.SendAsync(bytes.AsMemory(), WebSocketMessageType.Text, true, budget.Token);
    }
}

internal sealed class DeviceProtocolException(WebSocketCloseStatus code) : Exception("Device protocol rejected.")
{
    internal WebSocketCloseStatus Code { get; } = code;
}
