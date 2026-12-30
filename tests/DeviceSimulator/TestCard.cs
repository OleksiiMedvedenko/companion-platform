using System.Buffers.Binary;

// Synthetic picture: color bars, a checkerboard, the word SIM and the photo number
// as white squares. RGB565 with the high byte first, like the ESP32 camera driver.
internal static class TestCard
{
    internal const int Width = 320, Height = 240, Bytes = Width * Height * 2;
    private static readonly (byte R, byte G, byte B)[] Bars =
        [(255, 255, 255), (255, 255, 0), (0, 255, 255), (0, 255, 0), (255, 0, 255), (255, 0, 0), (0, 0, 255), (0, 0, 0)];
    private static readonly string[] Letters =
        ["####.###.#...#", "#.....#..##.##", "####..#..#.#.#", "...#..#..#...#", "####.###.#...#"];

    internal static (byte R, byte G, byte B) Pixel(int x, int y, int number)
    {
        var (column, row) = ((x - 48) / 16, (y - 72) / 16);
        if (x >= 48 && y >= 72 && row < Letters.Length && column < Letters[0].Length && Letters[row][column] == '#') return (0, 0, 0);
        if (y < 168) return Bars[x * Bars.Length / Width];
        if (y >= 200) return ((x / 20 + y / 20) % 2) == 0 ? ((byte)255, (byte)0, (byte)255) : ((byte)0, (byte)0, (byte)0);
        var square = x / 20;
        return y is >= 176 and < 192 && x % 20 < 12 && square < (number - 1) % 16 + 1 ? ((byte)255, (byte)255, (byte)255) : ((byte)0, (byte)0, (byte)255);
    }

    // A live view: eight small JPEG pictures of a moving ball, over and over.
    internal static readonly byte[][] Live = [.. Enumerable.Range(1, 8).Select(number =>
    {
        using var file = typeof(TestCard).Assembly.GetManifestResourceStream($"{number}.jpg")!;
        var bytes = new byte[file.Length];
        file.ReadExactly(bytes);
        return bytes;
    })];

    internal static byte[] Draw(int number)
    {
        var pixels = new byte[Bytes];
        for (var y = 0; y < Height; y++)
            for (var x = 0; x < Width; x++)
            {
                var (r, g, b) = Pixel(x, y, number);
                BinaryPrimitives.WriteUInt16BigEndian(pixels.AsSpan((y * Width + x) * 2), (ushort)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3));
            }
        return pixels;
    }
}
