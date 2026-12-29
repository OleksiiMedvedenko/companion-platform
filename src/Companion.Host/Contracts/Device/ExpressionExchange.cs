using Companion.Domain.Behavior;

namespace Companion.Host.Contracts.Device;

// Owner-requested presentation only, outside the semantic behavior reducer.
public sealed record ExpressionCommand(Guid Id, Guid CorrelationId, DateTimeOffset IssuedAt,
    long OutputGeneration, string Pose)
{
    public int V => 1;
    public string Type => "device.expression";
    public int TtlMs { get; init; } = 2000;
}

public sealed record ExpressionFrame(Guid SessionId, uint Seq, uint AnchorSeq, int RemainingMs,
    ExpressionCommand Command)
{
    public int V => 1;
    public string Type => "device.expression";
}

public static class ExpressionExchange
{
    public static bool IsPose(string? pose) => pose is "neutral" or "happy" or "affection" or "sad" or
        "angry" or "sleepy" or "surprised" or "curious" or "shy" or "wink" or "skeptical" or "thinking" or "crying" or "offended";

    public static ExpressionFrame? Prepare(ExpressionCommand command, PetState state, DateTimeOffset now,
        TimeSpan elapsed, Guid sessionId, uint seq, uint anchorSeq, bool supported, bool armed)
    {
        if (!supported || !armed || !ActionArbiter.Allows(state, ActionResource.Display) ||
            command.OutputGeneration != state.OutputGeneration || command.OutputGeneration is < 0 or > DisplayExchange.MaxGeneration ||
            !IsPose(command.Pose) || command.Id == Guid.Empty || command.CorrelationId == Guid.Empty ||
            sessionId == Guid.Empty || seq == 0 || anchorSeq == 0 || elapsed < TimeSpan.Zero ||
            command.IssuedAt.Offset != TimeSpan.Zero || now < command.IssuedAt) return null;
        var age = Math.Max(elapsed.TotalMilliseconds, (now - command.IssuedAt).TotalMilliseconds);
        if (command.TtlMs is not (2000 or 5000) || age >= 2000) return null;
        var remaining = (int)Math.Floor(command.TtlMs - age);
        return remaining <= command.TtlMs - 2000 + 10 ? null : new(sessionId, seq, anchorSeq, remaining, command);
    }
}
