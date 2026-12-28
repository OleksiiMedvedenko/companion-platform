using System.Text.Json.Serialization;

namespace Companion.Host.Contracts.Device;

// How the face is drawn. It needs no arm and lasts until the robot restarts.
public sealed record FaceLook(int Color, string Style)
{
    public static FaceLook Default { get; } = new(0x63D9FF, "pixel");

    // "pixel/63D9FF" or "soft/FF9AC6"
    public static FaceLook? Parse(string text)
    {
        var parts = text.Split('/');
        return parts is ["pixel" or "soft", { Length: 6 } color] && color.All(c => c is >= '0' and <= '9' or >= 'A' and <= 'F')
            ? new(Convert.ToInt32(color, 16), parts[0]) : null;
    }
}

// The whole wanted scene. Without an ID and without an ACK: the newest one is right.
public sealed record SceneFrame(Guid SessionId, uint Seq, uint SceneRevision, long OutputGeneration, int Color, string Style,
    bool Talking, string Pose, int HoldMs, StickScene? Stick = null)
{
    public int V => 1;
    public string Type => "gateway.scene";
    [JsonIgnore] public StickScene? Stick { get; } = Stick;
    [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] public int? Mood => Stick?.Mood;
    [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] public int? StickYaw => Stick?.Yaw;
    [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] public int? StickPitch => Stick?.Pitch;
}

// Only the newest revision knows these. 100 is the middle of the stick.
public sealed record StickScene(int Mood, int Yaw, int Pitch);

public sealed record StickPush(int Yaw, int Pitch)
{
    public static StickPush Middle { get; } = new(100, 100);

    // "160/100": 0 to 200 each, above 100 is the robot's own left and up
    public static StickPush? Parse(string text) =>
        text.Split('/') is [var yaw, var pitch] && Part(yaw) is { } y && Part(pitch) is { } p ? new(y, p) : null;

    private static int? Part(string text) => text.Length is >= 1 and <= 3 && text.All(char.IsAsciiDigit) &&
        (text.Length == 1 || text[0] != '0') && int.Parse(text) is <= 200 and var value ? value : null;
}
