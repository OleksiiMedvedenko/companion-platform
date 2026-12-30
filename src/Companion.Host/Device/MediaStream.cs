using System.Buffers.Binary;
using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

internal enum ChunkResult { Accepted, Final, Discarded, Done, Failed, Invalid }
internal enum StreamResult { Waiting, Done, Failed }

// The chunks of one operation, in order.
internal abstract class MediaTransfer
{
    internal const int HeaderBytes = 24;
    internal const int CameraPayload = 4072;
    internal abstract bool IsFinal { get; }
    internal abstract bool IsOverdue { get; }
    internal abstract void End();
    internal abstract ChunkResult Accept(ReadOnlySpan<byte> message);
}

// Pictures of a live view. Only the one in progress and the newest whole one are kept.
internal sealed class PictureStream(TimeProvider clock) : MediaTransfer
{
    internal const int MaxPicture = 65_536;
    private readonly byte[] _data = new byte[MaxPicture];
    private uint _index;
    private int _size;
    private long? _endedAt;

    internal override bool IsFinal => false;
    internal override bool IsOverdue => false;
    internal byte[]? Newest { get; private set; }

    internal override void End()
    {
        _endedAt ??= clock.GetTimestamp();
        Newest = null;
    }

    // Final: Newest is a new picture.
    internal override ChunkResult Accept(ReadOnlySpan<byte> message)
    {
        var length = message.Length - HeaderBytes;
        if ((_endedAt is { } ended && clock.GetElapsedTime(ended) >= MediaStream.Window) ||
            length is <= 0 or > CameraPayload || _size + length > MaxPicture || message[0] != 1 || message[1] != 4 ||
            message[2] > 1 || message[3] != 0 || BinaryPrimitives.ReadUInt32BigEndian(message[4..]) != _index) return ChunkResult.Invalid;
        _index++;
        message[HeaderBytes..].CopyTo(_data.AsSpan(_size));
        _size += length;
        if (message[2] == 0) return _endedAt is null ? ChunkResult.Accepted : ChunkResult.Discarded;
        var picture = _data.AsSpan(0, _size);
        _size = 0;
        if (picture.Length < 4 || picture is not [0xFF, 0xD8, .., 0xFF, 0xD9]) return ChunkResult.Invalid;
        if (_endedAt is not null) return ChunkResult.Discarded;
        Newest = picture.ToArray();
        return ChunkResult.Final;
    }
}

// One ordered media operation. Bytes are kept only while the operation is wanted.
internal sealed class MediaStream(DeviceCapability capability, int total, TimeProvider clock) : MediaTransfer
{
    internal static readonly TimeSpan Window = TimeSpan.FromSeconds(2);
    private byte[]? _data = new byte[total];
    private uint _index;
    private int _received;
    private bool _final;
    private long? _endedAt, _completedAt;
    private int _expected;

    internal override bool IsFinal => _final;

    // Hands over the bytes once, only after a consistent completion.
    internal byte[]? Take()
    {
        var data = _completedAt.HasValue && _final && _expected == _received ? _data : null;
        _data = null;
        return data;
    }

    // Late chunks of an ended operation stay valid for a bounded time, then close the connection.
    internal override void End()
    {
        _endedAt ??= clock.GetTimestamp();
        _data = null;
    }

    internal override ChunkResult Accept(ReadOnlySpan<byte> message)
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

    internal override bool IsOverdue => _completedAt is { } completed && !_final && clock.GetElapsedTime(completed) >= Window;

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
        if (length <= 0 || length > (kind == 1 ? CameraPayload : 1280) || length % 2 != 0 || message[0] != 1 ||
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
    private readonly Dictionary<Guid, MediaTransfer> _streams = [];

    internal void Open(Guid id, MediaTransfer stream) => _streams.Add(id, stream);

    internal ChunkResult Accept(ReadOnlySpan<byte> message)
    {
        var id = message.Length >= MediaTransfer.HeaderBytes ? new Guid(message[8..MediaTransfer.HeaderBytes], bigEndian: true) : Guid.Empty;
        return _streams.TryGetValue(id, out var stream) ? stream.Accept(message) : ChunkResult.Invalid;
    }
}
