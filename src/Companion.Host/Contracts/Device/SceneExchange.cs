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
    bool Talking, string Pose, int HoldMs)
{
    public int V => 1;
    public string Type => "gateway.scene";
}
