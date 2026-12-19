using System.Text;
using System.Text.Json.Nodes;
using Companion.Host.Contracts.Device;

var folder = args.Single();
var frames = JsonNode.Parse(File.ReadAllText(Path.Combine(folder, "session.example.json")))!.AsArray();
var negatives = JsonNode.Parse(File.ReadAllText(Path.Combine(folder, "session.cases.json")))!.AsArray();
var hash = File.ReadLines(Path.Combine(folder, "REVISION.sha256")).First();
var session = Guid.Parse(frames[1]!["sessionId"]!.GetValue<string>());
var expectedDevice = Guid.Parse(frames[0]!["deviceId"]!.GetValue<string>());
var ingress = new DeviceIngress();
var count = 0;
foreach (var entry in frames)
{
    var frame = entry!;
    var kind = frame["type"]!.GetValue<string>();
    var valid = Read(frame.ToJsonString(), out var decoded);
    // The device.reaction name is outbound despite its historical prefix.
    if (kind.StartsWith("gateway.", StringComparison.Ordinal) || kind == "device.reaction")
    {
        Check(!valid, "Wrong direction");
        continue;
    }
    Check(valid && decoded is not null, "Valid inbound");
    Check(decoded is DeviceHello h ? ingress.Open(h, expectedDevice, hash, session) : ingress.Admit(decoded!), "Order/identity");
    count++;
}
Check(count == 6, "Inbound count");
var negativeCount = 0;
foreach (var item in negatives)
{
    var change = item!.AsArray();
    var frame = frames[change[0]!.GetValue<int>()]!.DeepClone();
    var kind = frame["type"]!.GetValue<string>();
    if (kind.StartsWith("gateway.", StringComparison.Ordinal) || kind == "device.reaction") continue;
    frame[change[1]!.GetValue<string>()] = change[2]?.DeepClone();
    Check(!Read(frame.ToJsonString(), out _), "Negative fixture");
    negativeCount++;
}
var helloJson = frames[0]!.ToJsonString();
Check(!Read(helloJson.Insert(1, "\"v\":1,"), out _), "Duplicate property");
Check(!Read(helloJson.Replace("\"seq\":1", "\"seq\":1e0", StringComparison.Ordinal), out _), "Exponent");
Check(!DeviceInboundReader.TryRead(new byte[4097], out _), "Oversize");
Check(!DeviceInboundReader.TryRead(new byte[] { 0xff }, out _), "UTF8");
Check(Read(helloJson, out var helloMessage), "Hello");
var hello = (DeviceHello)helloMessage!;
Check(!new DeviceIngress().Open(hello, Guid.Empty, hash, session), "No principal");
Check(!new DeviceIngress().Open(hello, expectedDevice, new string('0',64), session), "Hash mismatch");
var fresh = new DeviceIngress();
Check(fresh.Open(hello, expectedDevice, hash, session), "Fresh session");
Check(Read(frames[2]!.ToJsonString(), out var heartbeatMessage), "Heartbeat");
var heartbeat = (DeviceHeartbeat)heartbeatMessage!;
Check(!fresh.Admit(heartbeat with { Seq = 3 }) && !fresh.IsOpen, "Sequence gap");
Check(fresh.Open(hello, expectedDevice, hash, Guid.NewGuid()), "Reconnect");
Check(!fresh.Admit(heartbeat) && !fresh.IsOpen, "Previous session");
Console.WriteLine($"PASS inbound codec and ordering: {count} inbound, {negativeCount} schema negatives, direction/auth/hash/sequence checks");

static bool Read(string value, out DeviceInbound? message) => DeviceInboundReader.TryRead(Encoding.UTF8.GetBytes(value), out message);
static void Check(bool value, string name) { if (!value) throw new InvalidOperationException(name); }
