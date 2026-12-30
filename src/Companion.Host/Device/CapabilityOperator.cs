using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

// Simulated comes from the private gateway configuration, never from the device.
public sealed record GatewayCapabilityStatus(bool Simulated, bool Connected, Guid? SessionId, bool Supported, bool Armed, string Stop,
    IReadOnlyList<CapabilityState> Capabilities, HeadTouchState HeadTouch, CameraState Camera);

// Operator routes for capabilities. DeviceGateway has already checked loopback,
// browser origin, query string and the operator credential.
internal static class CapabilityOperator
{
    private const string Prefix = "/device/operator/";
    private const string List = Prefix + "capabilities", Capture = Prefix + "camera/capture", Snapshot = Prefix + "camera/snapshot";
    private const string ViewStart = Prefix + "camera/view/start", ViewStop = Prefix + "camera/view/stop", Frame = Prefix + "camera/frame";
    private const string FrameHeader = "X-Companion-Frame";
    // Shorter than the time after which an unread view ends.
    private static readonly TimeSpan FrameWait = TimeSpan.FromSeconds(1);
    private const string Actions = Prefix + "capability/", Moves = Prefix + "motion/";

    internal static bool Matches(PathString path) => path.Value is { } text &&
        (text is List or Capture or Snapshot or ViewStart or ViewStop or Frame || text.StartsWith(Actions, StringComparison.Ordinal) ||
            text.StartsWith(Moves, StringComparison.Ordinal));

    internal static async Task HandleAsync(HttpContext context, DeviceGateway gateway)
    {
        var (request, response) = (context.Request, context.Response);
        var path = request.Path.Value!;
        response.Headers.CacheControl = "no-store";
        response.Headers.XContentTypeOptions = "nosniff";
        (CapabilityAction Action, DeviceCapability Capability, HeadMove Move)? command = null;
        var view = path is ViewStart or ViewStop;
        if (path is not (List or Snapshot or Frame) && !view)
        {
            command = path == Capture ? (CapabilityAction.Capture, DeviceCapability.Camera, default) : ParseAction(path);
            if (command is null) { response.StatusCode = 404; return; }
        }
        if (!(command is null && !view ? HttpMethods.IsGet(request.Method) : HttpMethods.IsPost(request.Method)) ||
            (request.ContentLength ?? 0) != 0 || request.Headers.ContainsKey("Transfer-Encoding"))
        { response.StatusCode = 400; return; }

        // Only the overview works without a session, because it is where a page learns the session.
        Guid? expected = null;
        if (request.Headers.TryGetValue("X-Companion-Session", out var header))
        {
            if (header.Count != 1 || !Guid.TryParseExact(header[0], "D", out var id) || id == Guid.Empty)
            { response.StatusCode = 400; return; }
            expected = id;
        }
        if (expected is null && path != List) { response.StatusCode = 400; return; }

        if (path == List)
        {
            var status = expected is { } session ? gateway.WithSession(session, active => Status(gateway, active))
                : Status(gateway, gateway.ActiveSession());
            if (status is null) { await Refuse(response, "sessionChanged", context.RequestAborted); return; }
            await response.WriteAsJsonAsync(status, context.RequestAborted);
            return;
        }
        if (path == Snapshot)
        {
            // An empty array stands for a live session without a snapshot.
            var found = gateway.WithSession(expected!.Value, active => active.Capabilities?.TakeSnapshotView() is { } view ? new[] { view } : []);
            if (found is null) { await Refuse(response, "sessionChanged", context.RequestAborted); return; }
            if (found.Length == 0) { response.StatusCode = 404; return; }
            var bmp = SnapshotImage.ToBmp(found[0].Pixels);
            response.Headers["X-Companion-Snapshot"] = found[0].Id.ToString("D");
            response.ContentType = "image/bmp";
            response.ContentLength = bmp.Length;
            await response.Body.WriteAsync(bmp, context.RequestAborted);
            return;
        }
        if (path == Frame) { await SendFrame(context, gateway, expected!.Value); return; }
        var reply = gateway.WithSession(expected!.Value, active => view ? active.RequestView(path == ViewStart)
                : active.RequestCapability(command!.Value.Action, command.Value.Capability, command.Value.Move))
            ?? new(false, "sessionChanged", null);
        response.StatusCode = reply.Accepted ? 202 : 409;
        await response.WriteAsJsonAsync(reply, context.RequestAborted);
    }

    // The request names the picture it already has. 204: no newer one yet.
    private static async Task SendFrame(HttpContext context, DeviceGateway gateway, Guid session)
    {
        var (response, after) = (context.Response, 0u);
        if (context.Request.Headers.TryGetValue(FrameHeader, out var known) &&
            (known.Count != 1 || !uint.TryParse(known[0], System.Globalization.NumberStyles.None, null, out after)))
        { response.StatusCode = 400; return; }
        var began = System.Diagnostics.Stopwatch.GetTimestamp();
        while (true)
        {
            var found = gateway.WithSession(session, active => active.Capabilities?.Picture(after) is { } picture ? new[] { picture } : []);
            if (found is null) { await Refuse(response, "sessionChanged", context.RequestAborted); return; }
            if (found.Length == 0) { await Refuse(response, "off", context.RequestAborted); return; }
            if (found[0].Jpeg is { } jpeg)
            {
                response.Headers[FrameHeader] = found[0].Number.ToString(System.Globalization.CultureInfo.InvariantCulture);
                response.ContentType = "image/jpeg";
                response.ContentLength = jpeg.Length;
                await response.Body.WriteAsync(jpeg, context.RequestAborted);
                return;
            }
            if (System.Diagnostics.Stopwatch.GetElapsedTime(began) >= FrameWait) { response.StatusCode = 204; return; }
            await Task.Delay(TimeSpan.FromMilliseconds(15), context.RequestAborted);
        }
    }

    private static async Task Refuse(HttpResponse response, string reason, CancellationToken token)
    {
        response.StatusCode = 409;
        await response.WriteAsJsonAsync(new CapabilityReply(false, reason, null), token);
    }

    private static (CapabilityAction, DeviceCapability, HeadMove)? ParseAction(string path)
    {
        if (path.StartsWith(Moves, StringComparison.Ordinal))
            return path[Moves.Length..] switch
            {
                "nod" => (CapabilityAction.Move, DeviceCapability.Motion, HeadMove.Nod),
                "shake" => (CapabilityAction.Move, DeviceCapability.Motion, HeadMove.Shake),
                "left" => (CapabilityAction.Move, DeviceCapability.Motion, HeadMove.Left),
                "right" => (CapabilityAction.Move, DeviceCapability.Motion, HeadMove.Right),
                "center" => (CapabilityAction.Move, DeviceCapability.Motion, HeadMove.Center),
                _ => null
            };
        var parts = path[Actions.Length..].Split('/');
        if (parts.Length != 2 || CapabilityExchange.Parse(parts[0]) is not { } capability) return null;
        return parts[1] switch
        {
            "enable" => (CapabilityAction.Enable, capability, default),
            "disable" => (CapabilityAction.Disable, capability, default),
            "recover" => (CapabilityAction.Recover, capability, default),
            _ => null
        };
    }

    private static GatewayCapabilityStatus Status(DeviceGateway gateway, GatewaySession? session)
    {
        var read = session?.StopStatus();
        var link = read?.Link;
        var connected = link?.Connected == true;
        var stop = read?.Stop switch { GatewayStop.Pending => "pending", GatewayStop.Confirmed => "confirmed", _ => "none" };
        if (!connected || session!.Capabilities is not { } capabilities)
            return new(gateway.Simulated, connected, connected ? link!.SessionId : null, false, connected && link!.Armed, stop,
                CapabilitySession.NoCapabilities, new(0, null, null), new(false, null, null));
        var (list, head, camera) = capabilities.Status();
        return new(gateway.Simulated, true, link!.SessionId, true, link.Armed, stop, list, head, camera);
    }
}
