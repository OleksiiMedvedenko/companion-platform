using System.Buffers.Binary;
using Companion.Host.Contracts.Device;
using Companion.Host.Device;
using Companion.Tests.Support;
using Xunit;

namespace Companion.Tests.Host;

public sealed class MediaStreamTests
{
    private static readonly DateTimeOffset Now = new(2026, 12, 26, 12, 0, 0, TimeSpan.Zero);

    [Fact]
    public void SharedMediaHeaderCasesGiveTheExpectedResult()
    {
        var command = Guid.Parse(CapabilityContract.Frame("capture")["command"]!["id"]!.GetValue<string>());
        foreach (var item in CapabilityContract.Load("cases.json")["media"]!.AsArray())
        {
            var (name, header, length) = (item![0]!.GetValue<string>(), Convert.FromHexString(item[1]!.GetValue<string>()), item[2]!.GetValue<int>());
            var capability = CapabilityExchange.Parse(item[3]!.GetValue<string>())!.Value;
            var (index, received, total) = (item[4]!.GetValue<uint>(), item[5]!.GetValue<int>(), item[6]!.GetValue<int>());
            var receiver = new MediaReceiver();
            receiver.Open(command, new MediaStream(capability, total, new ManualTimeProvider(Now)));
            var kind = (byte)(capability switch { DeviceCapability.Camera => 1, DeviceCapability.Speaker => 2, _ => 3 });
            // Bring the stream to the state named by the case.
            for (uint i = 0, left = (uint)received; i < index; i++)
            {
                var size = left / (index - i);
                size += size % 2;
                Assert.Equal(ChunkResult.Accepted, receiver.Accept(CapabilityContract.Chunk(kind, i, command, (int)size, false)));
                left -= size;
            }
            var expected = item[7]!.GetValue<string>() switch { "ok" => ChunkResult.Accepted, "final" => ChunkResult.Final, _ => ChunkResult.Invalid };
            Assert.True(expected == receiver.Accept([.. header, .. new byte[length]]), name);
        }
    }

    [Fact]
    public void SharedStreamCasesGiveTheExpectedResult()
    {
        foreach (var (name, steps) in CapabilityContract.Load("cases.json")["streams"]!.AsObject())
        {
            var clock = new ManualTimeProvider(Now);
            var receiver = new MediaReceiver();
            var streams = new Dictionary<string, (MediaStream Stream, byte Kind)>();
            var ids = new Dictionary<string, Guid> { ["a"] = Guid.NewGuid(), ["b"] = Guid.NewGuid() };
            var at = 0;
            foreach (var step in steps!.AsArray())
            {
                clock.Advance(TimeSpan.FromMilliseconds(step![0]!.GetValue<int>() - at));
                at = step[0]!.GetValue<int>();
                var (action, label) = (step[1]!.GetValue<string>(), step[2]!.GetValue<string>());
                var actual = "";
                switch (action)
                {
                    case "open":
                        var capability = CapabilityExchange.Parse(step[3]!.GetValue<string>())!.Value;
                        var stream = new MediaStream(capability, step[4]!.GetValue<int>(), clock);
                        receiver.Open(ids[label], stream);
                        streams[label] = (stream, (byte)(capability switch { DeviceCapability.Camera => 1, DeviceCapability.Speaker => 2, _ => 3 }));
                        continue;
                    case "end":
                        streams[label].Stream.End();
                        continue;
                    case "chunk":
                        var kind = streams.TryGetValue(label, out var known) ? known.Kind : (byte)2;
                        actual = receiver.Accept(CapabilityContract.Chunk(kind, step[3]!.GetValue<uint>(), ids[label], step[4]!.GetValue<int>(),
                            step[5]!.GetValue<int>() == 1)) switch
                        {
                            ChunkResult.Accepted => "ok", ChunkResult.Final => "final", ChunkResult.Discarded => "discard",
                            ChunkResult.Done => "done", ChunkResult.Failed => "failed", _ => "close"
                        };
                        break;
                    case "completed":
                        actual = streams[label].Stream.Complete(step[3]!.GetValue<int>()) switch
                        {
                            StreamResult.Waiting => "waiting", StreamResult.Done => "done", _ => "failed"
                        };
                        break;
                    case "tick":
                        actual = streams[label].Stream.IsOverdue ? "failed" : "waiting";
                        break;
                }
                Assert.True(step.AsArray()[^1]!.GetValue<string>() == actual, $"{name} at {at}: {actual}");
            }
        }
    }

    [Fact]
    public void BytesAreHandedOverOnceAndNeverAfterAnEnd()
    {
        var clock = new ManualTimeProvider(Now);
        var id = Guid.NewGuid();
        var stream = new MediaStream(DeviceCapability.Camera, 4, clock);
        Assert.Equal(ChunkResult.Final, stream.Accept(CapabilityContract.Chunk(1, 0, id, 4, true, 7)));
        Assert.Equal(StreamResult.Done, stream.Complete(4));
        Assert.Equal([7, 7, 7, 7], stream.Take());
        Assert.Null(stream.Take());

        stream = new MediaStream(DeviceCapability.Camera, 4, clock);
        stream.End();
        Assert.Equal(ChunkResult.Discarded, stream.Accept(CapabilityContract.Chunk(1, 0, id, 4, true, 7)));
        Assert.Equal(StreamResult.Failed, stream.Complete(4));
        Assert.Null(stream.Take());
    }

    [Fact]
    public void SnapshotBecomesAnUprightBitmap()
    {
        var pixels = new byte[SnapshotImage.Bytes];
        BinaryPrimitives.WriteUInt16BigEndian(pixels, 0xf800);
        BinaryPrimitives.WriteUInt16BigEndian(pixels.AsSpan(pixels.Length - 2), 0x001f);
        var bmp = SnapshotImage.ToBmp(pixels);
        Assert.Equal(54 + 320 * 240 * 3, bmp.Length);
        Assert.Equal("BM"u8.ToArray(), bmp[..2]);
        Assert.Equal(bmp.Length, BitConverter.ToInt32(bmp, 2));
        Assert.Equal((320, 240), (BitConverter.ToInt32(bmp, 18), BitConverter.ToInt32(bmp, 22)));
        // Rows are stored bottom up in blue, green, red order.
        Assert.Equal([0, 0, 255], bmp[(54 + 239 * 960)..(54 + 239 * 960 + 3)]);
        Assert.Equal([255, 0, 0], bmp[(54 + 959 - 2)..(54 + 960)]);
        Assert.Throws<ArgumentException>(() => SnapshotImage.ToBmp(pixels.AsSpan(2)));
    }

    [Theory]
    [InlineData(63, 0, 1f)] // bright enough, unchanged
    [InlineData(42, 0, 1f)]
    [InlineData(26, 0, 2f)]
    [InlineData(5, 0, 4f)] // never more than four times
    [InlineData(26, 700, 2f)] // a small lamp does not decide
    public void ADarkPhotoIsBrightened(int green, int lamp, float gain)
    {
        var pixels = new byte[SnapshotImage.Bytes];
        for (var at = 0; at < pixels.Length; at += 2)
            BinaryPrimitives.WriteUInt16BigEndian(pixels.AsSpan(at), (ushort)((at / 2 < lamp ? 63 : green) << 5));
        Assert.Equal(gain, SnapshotImage.Gain(pixels));
        Assert.Equal(Math.Min(255, (int)(green * 255 * gain / 63)), SnapshotImage.ToBmp(pixels)[55]);
    }
}
