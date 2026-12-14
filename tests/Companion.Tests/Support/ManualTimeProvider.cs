namespace Companion.Tests.Support;

internal sealed class ManualTimeProvider(DateTimeOffset initial) : TimeProvider
{
    private DateTimeOffset _now = initial;

    private long _timestamp;

    public override DateTimeOffset GetUtcNow() => _now;
    public override long TimestampFrequency => TimeSpan.TicksPerSecond;
    public override long GetTimestamp() => _timestamp;

    public void Advance(TimeSpan duration)
    {
        _now = _now.Add(duration);
        _timestamp += duration.Ticks;
    }
}
