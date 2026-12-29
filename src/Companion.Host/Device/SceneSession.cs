using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

// The scene of one session. The caller holds the session lock. Only the newest scene waits.
internal sealed class SceneSession(Guid sessionId, FaceLook? look, TimeProvider clock, bool sticks = false, bool feels = false)
{
    // Studio repeats talk-on every 1.5 s. The mouth stops by itself when the PC is gone.
    internal static readonly TimeSpan Hold = TimeSpan.FromSeconds(4);
    private static readonly TimeSpan Gap = TimeSpan.FromMilliseconds(100);
    // Studio repeats a held stick every 150 ms. The robot itself waits 500 ms.
    internal static readonly TimeSpan StickHold = TimeSpan.FromMilliseconds(400);
    private StickPush _stick = StickPush.Middle;
    private long _pushedAt;
    private int _mood = 50; // what the robot assumes
    private FaceLook? _look = look;
    private string? _pose; // while the PC speaks
    private long _talkedAt;
    private long? _sentAt;
    private uint _revision;
    private bool _changed = look is not null;

    internal DeviceState? Reported { get; set; }

    internal bool Sticks => sticks;
    // The robot tells how petting feels to it and knows the crying and the offended face.
    internal bool Feels => feels;

    internal void Push(StickPush push)
    {
        // Every repeat goes out, because the robot counts from the last one.
        _changed |= push != StickPush.Middle || _stick != push;
        _stick = push;
        _pushedAt = clock.GetTimestamp();
    }

    internal void Wear(FaceLook wanted)
    {
        if (_look == wanted) return;
        _look = wanted;
        _changed = true;
    }

    internal void Talk(string pose)
    {
        _pose = pose;
        _talkedAt = clock.GetTimestamp();
        _changed = true;
    }

    internal void Quiet()
    {
        if (_pose is null) return;
        _pose = null;
        _changed = true;
    }

    internal SceneFrame? Next(uint seq, long generation, int mood = 50)
    {
        if (_pose is not null && clock.GetElapsedTime(_talkedAt) >= Hold) Quiet();
        if (_stick != StickPush.Middle && clock.GetElapsedTime(_pushedAt) >= StickHold) Push(StickPush.Middle);
        if (sticks && mood != _mood) (_mood, _changed) = (mood, true);
        if (!_changed || (_sentAt is { } sent && clock.GetElapsedTime(sent) < Gap)) return null;
        _changed = false;
        _sentAt = clock.GetTimestamp();
        var (color, style) = _look ?? FaceLook.Default;
        return new(sessionId, seq, ++_revision, generation, color, style, _pose is not null, _pose ?? "neutral",
            _pose is null ? 0 : (int)(Hold - clock.GetElapsedTime(_talkedAt)).TotalMilliseconds,
            sticks ? new(_mood, _stick.Yaw, _stick.Pitch) : null);
    }
}
