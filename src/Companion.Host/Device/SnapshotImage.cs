using System.Buffers.Binary;

namespace Companion.Host.Device;

// In-memory QVGA RGB565 to 24-bit BMP. The contract does not name the byte order;
// the high byte is read first, as the ESP32 camera driver delivers it.
internal static class SnapshotImage
{
    internal const int Width = 320, Height = 240, Bytes = Width * Height * 2;
    private const int Header = 54;

    internal static byte[] ToBmp(ReadOnlySpan<byte> pixels)
    {
        if (pixels.Length != Bytes) throw new ArgumentException("Unexpected frame size.", nameof(pixels));
        var bmp = new byte[Header + Width * Height * 3];
        bmp[0] = (byte)'B';
        bmp[1] = (byte)'M';
        BinaryPrimitives.WriteInt32LittleEndian(bmp.AsSpan(2), bmp.Length);
        BinaryPrimitives.WriteInt32LittleEndian(bmp.AsSpan(10), Header);
        BinaryPrimitives.WriteInt32LittleEndian(bmp.AsSpan(14), 40);
        BinaryPrimitives.WriteInt32LittleEndian(bmp.AsSpan(18), Width);
        BinaryPrimitives.WriteInt32LittleEndian(bmp.AsSpan(22), Height);
        bmp[26] = 1;
        bmp[28] = 24;
        BinaryPrimitives.WriteInt32LittleEndian(bmp.AsSpan(34), bmp.Length - Header);
        for (var y = 0; y < Height; y++)
        {
            var target = Header + (Height - 1 - y) * Width * 3;
            for (var x = 0; x < Width; x++, target += 3)
            {
                var value = BinaryPrimitives.ReadUInt16BigEndian(pixels[((y * Width + x) * 2)..]);
                bmp[target] = (byte)((value & 0x1f) * 255 / 31);
                bmp[target + 1] = (byte)(((value >> 5) & 0x3f) * 255 / 63);
                bmp[target + 2] = (byte)((value >> 11) * 255 / 31);
            }
        }
        return bmp;
    }
}
