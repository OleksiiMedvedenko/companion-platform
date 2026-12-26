using System.Buffers.Binary;
using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

internal enum ChunkResult { Accepted, Final, Discarded, Done, Failed, Invalid }
internal enum StreamResult { Waiting, Done, Failed }

// One ordered media operation. Bytes are kept only while the operation is wanted.
internal sealed class MediaStream(DeviceCapability capability, int total, TimeProvider clock)
{
    internal const int HeaderBytes = 24;
    internal static readonly TimeSpan Window = TimeSpan.FromSeconds(2);
    private byte[]? _data = new byte[total];
    private uint _index;
    private int _received;
    private bool _final;
    private long? _endedAt, _completedAt;
    private int _expected;

    internal bool IsFinal => _final;

    // Hands over the bytes once, only after a consistent completion.
    internal byte[]? Take()
    {
        var data = _completedAt.HasValue && _final && _expected == _received ? _data : null;
        _data = null;
        return data;
    }

    // Late chunks of an ended operation stay valid for a bounded time, then close the connection.
    internal void End()
    {
        _endedAt ??= clock.GetTimestamp();
        _data = null;
    }

    internal ChunkResult Accept(ReadOnlySpan<byte> message)
    {
        if (_final || (_endedAt is { } ended && clock.GetElapsedTime(ended) >= Window) || !IsValid(message))
            return ChunkResult.Invalid;
        var payload = message[HeaderBytes..];
        if (_data is not null) payload.CopyTo(_data.AsSpan(_received));
        _index++;
        _received += payload.Length;
        _final = message[2] == 1;
        if (_data is null) return ChunkResult.Discarded;
        if (!_final) return ChunkResult.Accepted;
        if (!_completedAt.HasValue) return ChunkResult.Final;
        return _expected == _received ? ChunkResult.Done : ChunkResult.Failed;
    }

    // The device End and the final chunk may arrive in either order.
    internal StreamResult Complete(int bytes)
    {
        _completedAt = clock.GetTimestamp();
        _expected = bytes;
        if (_data is null) return StreamResult.Failed;
        return !_final ? StreamResult.Waiting : bytes == _received ? StreamResult.Done : StreamResult.Failed;
    }

    internal bool IsOverdue => _completedAt is { } completed && !_final && clock.GetElapsedTime(completed) >= Window;

    private bool IsValid(ReadOnlySpan<byte> message)
    {
        var kind = capability switch
        {
            DeviceCapability.Camera => 1,
            DeviceCapability.Speaker => 2,
            DeviceCapability.Microphone => 3,
            _ => 0
        };
        var length = message.Length - HeaderBytes;
        if (length <= 0 || length > (kind == 1 ? 4072 : 1280) || length % 2 != 0 || message[0] != 1 ||
            message[1] != kind || message[2] > 1 || message[3] != 0 ||
            BinaryPrimitives.ReadUInt32BigEndian(message[4..]) != _index || _received + length > total) return false;
        var final = message[2] == 1;
        var full = _received + length == total;
        return kind == 3 ? final || !full : final == full;
    }
}

// Streams of one media connection. They never move to another connection.
internal sealed class MediaReceiver
{
    private readonly Dictionary<Guid, MediaStream> _streams = [];

    internal void Open(Guid id, MediaStream stream) => _streams.Add(id, stream);

    internal ChunkResult Accept(ReadOnlySpan<byte> message)
    {
        var id = message.Length >= MediaStream.HeaderBytes ? new Guid(message[8..MediaStream.HeaderBytes], bigEndian: true) : Guid.Empty;
        return _streams.TryGetValue(id, out var stream) ? stream.Accept(message) : ChunkResult.Invalid;
    }
}
