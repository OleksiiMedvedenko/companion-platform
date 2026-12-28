using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

// The scene of one session. The caller holds the session lock. Only the newest scene waits.
internal sealed class SceneSession(Guid sessionId, FaceLook? look, TimeProvider clock)
{
    // Studio repeats talk-on every 1.5 s. The mouth stops by itself when the PC is gone.
    internal static readonly TimeSpan Hold = TimeSpan.FromSeconds(4);
    private static readonly TimeSpan Gap = TimeSpan.FromMilliseconds(100);
    private FaceLook? _look = look;
    private string? _pose; // while the PC speaks
    private long _talkedAt;
    private long? _sentAt;
    private uint _revision;
    private bool _changed = look is not null;

    internal DeviceState? Reported { get; set; }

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

    internal SceneFrame? Next(uint seq, long generation)
    {
        if (_pose is not null && clock.GetElapsedTime(_talkedAt) >= Hold) Quiet();
        if (!_changed || (_sentAt is { } sent && clock.GetElapsedTime(sent) < Gap)) return null;
        _changed = false;
        _sentAt = clock.GetTimestamp();
        var (color, style) = _look ?? FaceLook.Default;
        return new(sessionId, seq, ++_revision, generation, color, style, _pose is not null, _pose ?? "neutral",
            _pose is null ? 0 : (int)(Hold - clock.GetElapsedTime(_talkedAt)).TotalMilliseconds);
    }
}
