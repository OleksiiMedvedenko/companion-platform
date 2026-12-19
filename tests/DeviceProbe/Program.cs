using System.Text.Json;
using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Host.Contracts;
using Companion.Host.Contracts.Device;

var now = new DateTimeOffset(2026, 12, 14, 12, 0, 0, TimeSpan.Zero);
var session = Guid.Parse("93db54b9-8839-4051-977a-4a46ec649263");
var command = new ReactionCommand(Guid.Parse("7971a6df-7014-42f4-9984-69657fb65e38"),
    Guid.Parse("0672c2d4-44ae-47cc-870c-2c3cad78c499"), now, 0,
    new(Emotion.Happy, FaceAnimation.Blush));
var state = new PetState();
var frame = DisplayExchange.Prepare(command, state, now.AddMilliseconds(100),
    TimeSpan.FromMilliseconds(110), session, 3, 2, true, true)
    ?? throw new InvalidOperationException("Valid command rejected");
Check(frame.RemainingMs == 1890, "Conservative age");
Check(DisplayExchange.Prepare(command, state, now.AddMilliseconds(100), TimeSpan.FromMilliseconds(2000),
    session, 3, 2, true, true) is null, "Monotonic expiry");
Check(DisplayExchange.Prepare(command, state, now.AddMilliseconds(2000), TimeSpan.FromMilliseconds(100),
    session, 3, 2, true, true) is null, "UTC expiry");
Check(DisplayExchange.Prepare(command, state, now, TimeSpan.Zero, session, 3, 2, false, true) is null, "Auth");
Check(DisplayExchange.Prepare(command, state, now, TimeSpan.Zero, session, 3, 2, true, false) is null, "Arm");
Check(DisplayExchange.Prepare(command with { Payload = new(Emotion.Neutral, FaceAnimation.Blush) },
    state, now, TimeSpan.Zero, session, 3, 2, true, true) is null, "Pose pair");
var ack = new DisplayAck(session, 7, command.Id, command.CorrelationId, 0, "applied");
Check(DisplayExchange.Matches(frame, ack), "Match");
Check(!DisplayExchange.Matches(frame, ack with { CommandId = Guid.Empty }), "Wrong ID");
Check(!DisplayExchange.Matches(frame, ack with { SessionId = Guid.Empty }), "Wrong session");
Check(!DisplayExchange.Matches(frame, ack with { Result = "received" }), "Wrong result");
var options = new JsonSerializerOptions();
SimulationJson.Configure(options);
Console.WriteLine(JsonSerializer.Serialize(frame, options));
Console.WriteLine("PASS host candidate (10 assertions)");

static void Check(bool condition, string name)
{
    if (!condition) throw new InvalidOperationException(name);
}
