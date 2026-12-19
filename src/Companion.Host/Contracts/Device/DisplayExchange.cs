using Companion.Application.Simulation;
using Companion.Domain.Behavior;

namespace Companion.Host.Contracts.Device;

// Offline candidate only. Not registered in DI or connected to any route.
public sealed record DisplayFrame(Guid SessionId, uint Seq, uint AnchorSeq, int RemainingMs, ReactionCommand Command)
{
    public int V => 1;
    public string Type => "device.reaction";
}

public sealed record DisplayAck(Guid SessionId, uint Seq, Guid CommandId, Guid CorrelationId,
    long OutputGeneration, string Result)
{
    public int V => 1;
    public string Type => "device.ack";
}

public static class DisplayExchange
{
    public const long MaxGeneration = 9007199254740991L;

    // authenticated/armed and the heartbeat proof must come from the future
    // session adapter, not wire fields. elapsed is from the ORIGINAL issue time
    // measured on the host monotonic clock; never reset it at dispatch.
    public static DisplayFrame? Prepare(ReactionCommand command, PetState state, DateTimeOffset now,
        TimeSpan elapsed, Guid sessionId, uint seq, uint anchorSeq, bool authenticated, bool armed)
    {
        if (!authenticated || !armed || sessionId == Guid.Empty || seq == 0 || anchorSeq == 0 ||
            command.Id == Guid.Empty || command.CorrelationId == Guid.Empty ||
            command.OutputGeneration is < 0 or > MaxGeneration || elapsed < TimeSpan.Zero ||
            !command.IsExecutable(state, now) || command.IssuedAt.Offset != TimeSpan.Zero ||
            !ValidPose(command.Payload)) return null;

        var age = Math.Max(elapsed.TotalMilliseconds, (now - command.IssuedAt).TotalMilliseconds);
        if (age >= command.TtlMs) return null;
        var remaining = (int)Math.Floor(command.TtlMs - age);
        if (remaining <= 10) return null;
        return new(sessionId, seq, anchorSeq, remaining, command);
    }

    public static bool Matches(DisplayFrame frame, DisplayAck ack) =>
        Matches(frame.SessionId, frame.Command.Id, frame.Command.CorrelationId, frame.Command.OutputGeneration, ack);

    public static bool Matches(Guid sessionId, Guid commandId, Guid correlationId, long generation, DisplayAck ack) =>
        ack.Seq != 0 && ack.SessionId == sessionId && ack.CommandId == commandId &&
        ack.CorrelationId == correlationId && ack.OutputGeneration == generation &&
        ack.Result is "applied" or "expired" or "duplicate" or "rejected";

    private static bool ValidPose(Reaction reaction) => reaction.Animation switch
    {
        FaceAnimation.Blush or FaceAnimation.Greeting => reaction.Emotion == Emotion.Happy,
        FaceAnimation.LookAround => reaction.Emotion == Emotion.Neutral,
        _ => false
    };
}
