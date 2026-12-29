using System.Net;
using System.Net.WebSockets;
using Companion.Application.Dialog;
using Companion.Application.Simulation;
using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

public sealed record GatewayStatus(bool Connected, Guid? SessionId, bool Armed, bool Muted,
    long TouchCount, int? FreeHeap, int? FreePsram, string? LastDisplayAck);

// Confirmed means that the robot acknowledged the disarmed state in this session and
// nothing was armed since. The camera sensor may still be finishing after that.
public enum GatewayStop { None, Pending, Confirmed }

public sealed record GatewayExpressionStatus(string Pose, string Result);
// The last report of the robot about itself.
public sealed record GatewayRobotState(string Pose, string Source, bool Talking, string Rest, string Move, uint SceneRevision, string Feeling, uint Pets);
public sealed record GatewayPhysicalStatus(GatewayStatus Status, long LcdReactionsApplied,
    bool ExpressionsSupported, bool ExpressionReady, GatewayExpressionStatus? LastExpression, bool DialogExpressions = false,
    bool SceneSupported = false, GatewayRobotState? Robot = null, bool StickSupported = false);

// The only entry point on the dedicated TLS listener. The regular Host routes
// are never dispatched here. Local operator credentials are separate.
public sealed class DeviceGateway(GatewaySettings settings, SimulationService simulation, TimeProvider clock)
{
    private readonly object _gate = new();
    private readonly Guid _hostId = Guid.NewGuid();
    private GatewaySession? _active;
    private bool _accepting, _acceptingMedia;
    private FaceLook? _look; // chosen in Studio, for this and every later session

    internal sealed record DialogPermission(GatewaySession Session, (long Epoch, long Generation) Value);

    internal DialogPermission? CaptureDialogPermission()
    {
        lock (_gate)
        {
            return _active?.CaptureDialogPermission() is { } permission ? new(_active, permission) : null;
        }
    }

    internal void CompleteDialog(DialogPermission? permission, DialogResult result)
    {
        lock (_gate)
        {
            if (permission is not null && ReferenceEquals(_active, permission.Session))
                permission.Session.RequestDialogExpression(result, permission.Value);
        }
    }

    public async Task HandleAsync(HttpContext context)
    {
        // Media exists only while a session that negotiated capabilities is live.
        var media = context.Request.Path == "/device/v1/media" ? ActiveCapabilities() : null;
        if (!context.Request.IsHttps || (context.Request.Path != "/device/v1/ws" && media is null) || context.Request.QueryString.HasValue)
        { context.Response.StatusCode = 404; return; }
        if (context.Request.Headers.ContainsKey("Origin") || !settings.IsDevice(context.Request.Headers.Authorization))
        { context.Response.StatusCode = 401; return; }
        if (!context.WebSockets.IsWebSocketRequest)
        { context.Response.StatusCode = 400; return; }
        if (media is not null) { await HandleMediaAsync(context, media); return; }
        lock (_gate)
        {
            if (_accepting) { context.Response.StatusCode = 409; return; }
            _accepting = true;
        }
        GatewaySession? session = null;
        WebSocket? socket = null;
        try
        {
            socket = await context.WebSockets.AcceptWebSocketAsync();
            using var helloBudget = CancellationTokenSource.CreateLinkedTokenSource(context.RequestAborted);
            helloBudget.CancelAfter(TimeSpan.FromSeconds(2));
            var hello = await GatewayWire.Receive(socket, helloBudget.Token) as DeviceHello;
            var ingress = new DeviceIngress();
            var id = Guid.NewGuid();
            if (hello is null || !GatewaySettings.SupportsRevision(hello.ContractHash) ||
                !ingress.Open(hello, settings.DeviceId, hello.ContractHash, id))
                throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
            await GatewayWire.Send(socket, new { v = 1, type = "gateway.welcome", seq = 1, sessionId = id,
                hostId = _hostId, deviceId = hello.DeviceId, bootId = hello.BootId, contractHash = hello.ContractHash }, context.RequestAborted);
            var extended = GatewaySettings.HasCapabilities(hello.ContractHash);
            lock (_gate)
            {
                _active = session = new(socket, ingress, id, simulation, clock, hello.ContractHash != GatewaySettings.WireRevision,
                    extended || hello.ContractHash == GatewaySettings.EffectsWireRevision,
                    extended ? new CapabilitySession(hello, id, clock) : null,
                    extended ? new SceneSession(id, _look, clock, extended, GatewaySettings.HasFeelings(hello.ContractHash)) : null);
            }
            await session.RunAsync(context.RequestAborted);
        }
        catch (DeviceProtocolException error)
        {
            if (socket is not null)
            {
                using var budget = new CancellationTokenSource(TimeSpan.FromMilliseconds(500));
                try { await socket.CloseOutputAsync(error.Code, "Device session rejected", budget.Token); }
                catch (Exception closeError) when (closeError is OperationCanceledException or WebSocketException or InvalidOperationException) { }
            }
        }
        catch (Exception error) when (error is OperationCanceledException or WebSocketException or IOException)
        {
            // No frame or credential is logged. A disposed socket fails closed.
        }
        finally
        {
            session?.Disconnect();
            socket?.Dispose();
            lock (_gate) { _active = null; _accepting = false; }
        }
    }

    private CapabilitySession? ActiveCapabilities()
    {
        lock (_gate) { return _active?.Capabilities is { AcceptsMedia: true } capabilities ? capabilities : null; }
    }

    // Reads binary chunks only. The media connection never writes after its welcome.
    private async Task HandleMediaAsync(HttpContext context, CapabilitySession capabilities)
    {
        lock (_gate)
        {
            if (_acceptingMedia) { context.Response.StatusCode = 409; return; }
            _acceptingMedia = true;
        }
        var accepting = true;
        using var lifetime = CancellationTokenSource.CreateLinkedTokenSource(context.RequestAborted);
        var connection = new MediaConnection(lifetime);
        WebSocket? socket = null;
        try
        {
            socket = await context.WebSockets.AcceptWebSocketAsync();
            var bytes = new byte[DeviceInboundReader.MaxBytes + 1];
            using (var budget = CancellationTokenSource.CreateLinkedTokenSource(lifetime.Token))
            {
                budget.CancelAfter(TimeSpan.FromSeconds(2));
                if (await GatewayWire.ReceiveInto(socket, bytes, WebSocketMessageType.Text, budget.Token) is not { } length ||
                    !DeviceInboundReader.TryReadMediaHello(bytes.AsMemory(0, length), out var hello))
                    throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
                MediaBinding binding;
                while ((binding = capabilities.Bind(hello!)) == MediaBinding.Wait)
                    await Task.Delay(TimeSpan.FromMilliseconds(10), budget.Token);
                if (binding != MediaBinding.Ready) throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
                await GatewayWire.Send(socket, new { v = 1, type = "media.welcome", seq = 1, sessionId = hello!.SessionId,
                    deviceId = hello.DeviceId, bootId = hello.BootId, grantId = hello.GrantId, contractHash = hello.ContractHash }, budget.Token);
                if (!capabilities.Attach(hello, connection)) throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
            }
            lock (_gate) { _acceptingMedia = accepting = false; }
            while (await GatewayWire.ReceiveInto(socket, bytes, WebSocketMessageType.Binary, lifetime.Token) is { } length)
                if (!capabilities.Deliver(connection, bytes.AsSpan(0, length))) throw new DeviceProtocolException(WebSocketCloseStatus.PolicyViolation);
            await CloseMedia(socket, WebSocketCloseStatus.NormalClosure);
        }
        catch (DeviceProtocolException error)
        {
            capabilities.Detach(connection);
            if (socket is not null) await CloseMedia(socket, error.Code);
        }
        catch (Exception error) when (error is OperationCanceledException or WebSocketException or IOException)
        {
            // Payloads, sizes and identities are never logged.
        }
        finally
        {
            capabilities.Detach(connection);
            socket?.Dispose();
            if (accepting) lock (_gate) { _acceptingMedia = false; }
        }
    }

    private static async Task CloseMedia(WebSocket socket, WebSocketCloseStatus code)
    {
        using var budget = new CancellationTokenSource(TimeSpan.FromMilliseconds(500));
        try { await socket.CloseOutputAsync(code, "Device media closed", budget.Token); }
        catch (Exception error) when (error is OperationCanceledException or WebSocketException or InvalidOperationException) { }
    }

    public async Task HandleOperatorAsync(HttpContext context)
    {
        // Local operator capability is not auto-exposed through Studio/browser APIs.
        if (!IPAddress.IsLoopback(context.Connection.RemoteIpAddress ?? IPAddress.None) ||
            context.Request.Headers.ContainsKey("Origin") || context.Request.QueryString.HasValue ||
            !settings.IsOperator(context.Request.Headers.Authorization))
        { context.Response.StatusCode = 401; return; }
        if (HttpMethods.IsGet(context.Request.Method) && context.Request.Path == "/device/operator/status")
        { await context.Response.WriteAsJsonAsync(Status(), context.RequestAborted); return; }
        if (HttpMethods.IsGet(context.Request.Method) && context.Request.Path == "/device/operator/physical-status")
        { await context.Response.WriteAsJsonAsync(PhysicalStatus(), context.RequestAborted); return; }
        if (CapabilityOperator.Matches(context.Request.Path))
        { await CapabilityOperator.HandleAsync(context, this); return; }
        if (!HttpMethods.IsPost(context.Request.Method) || (context.Request.ContentLength ?? 0) != 0 ||
            context.Request.Headers.ContainsKey("Transfer-Encoding"))
        { context.Response.StatusCode = 400; return; }
        var path = context.Request.Path.Value ?? "";
        const string lookPrefix = "/device/operator/look/";
        var look = path.StartsWith(lookPrefix, StringComparison.Ordinal) ? FaceLook.Parse(path[lookPrefix.Length..]) : null;
        const string stickPrefix = "/device/operator/stick/";
        var push = path.StartsWith(stickPrefix, StringComparison.Ordinal) ? StickPush.Parse(path[stickPrefix.Length..]) : null;
        const string expressionPrefix = "/device/operator/expression/";
        var pose = path.StartsWith(expressionPrefix, StringComparison.Ordinal) ? path[expressionPrefix.Length..] : null;
        var action = path switch
        {
            "/device/operator/arm" => "arm",
            "/device/operator/stop" => "stop",
            "/device/operator/greet" => "greet",
            "/device/operator/dialog-on" => "dialog-on",
            "/device/operator/dialog-off" => "dialog-off",
            "/device/operator/talk-on" => "talk-on",
            "/device/operator/talk-off" => "talk-off",
            _ when look is not null => "look",
            _ when push is not null => "stick",
            _ => ExpressionExchange.IsPose(pose) ? "expression" : null
        };
        if (action is null) { context.Response.StatusCode = 404; return; }
        // Browser bridge actions are bound to the exact observed session. Legacy
        // authenticated CLI requests may omit the header; a supplied one is strict.
        Guid? expectedSession = null;
        if (context.Request.Headers.TryGetValue("X-Companion-Session", out var sessionHeader))
        {
            if (sessionHeader.Count != 1 || !Guid.TryParseExact(sessionHeader[0], "D", out var session) || session == Guid.Empty)
            { context.Response.StatusCode = 400; return; }
            expectedSession = session;
        }
        if (action is "expression" or "dialog-on" or "dialog-off" or "look" or "stick" or "talk-on" or "talk-off" && expectedSession is null)
        { context.Response.StatusCode = 400; return; }
        bool accepted;
        lock (_gate)
        {
            accepted = (expectedSession is null || _active?.Status().SessionId == expectedSession) && (action switch
            {
                "arm" => _active?.RequestArm() == true,
                "stop" => _active?.RequestStop() == true,
                "greet" => _active?.RequestGreeting() == true,
                "expression" => _active?.RequestExpression(pose!) == true,
                "dialog-on" => _active?.SetDialogExpressions(true) == true,
                "dialog-off" => _active?.SetDialogExpressions(false) == true,
                "look" => _active?.Wear(look!) == true,
                "stick" => _active?.Push(push!) == true,
                "talk-on" => _active?.Talk(true) == true,
                "talk-off" => _active?.Talk(false) == true,
                _ => false
            });
            if (accepted && look is not null) _look = look;
        }
        context.Response.StatusCode = accepted ? 202 : 409;
        await context.Response.WriteAsJsonAsync(new { accepted }, context.RequestAborted);
    }

    internal bool Simulated => settings.Simulated;

    // Runs against the exact observed session, or not at all.
    internal T? WithSession<T>(Guid expected, Func<GatewaySession, T> read) where T : class
    {
        lock (_gate) { return _active is { } session && session.Status().SessionId == expected ? read(session) : null; }
    }

    internal GatewaySession? ActiveSession()
    {
        lock (_gate) { return _active; }
    }

    private GatewayPhysicalStatus PhysicalStatus()
    {
        lock (_gate) { return _active?.PhysicalStatus() ?? new(new(false, null, false, true, 0, null, null, null), 0, false, false, null); }
    }

    private GatewayStatus Status()
    {
        lock (_gate) { return _active?.Status() ?? new(false, null, false, true, 0, null, null, null); }
    }
}
