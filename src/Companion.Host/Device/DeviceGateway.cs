using System.Net;
using System.Net.WebSockets;
using Companion.Application.Dialog;
using Companion.Application.Simulation;
using Companion.Host.Contracts.Device;

namespace Companion.Host.Device;

public sealed record GatewayStatus(bool Connected, Guid? SessionId, bool Armed, bool Muted,
    long TouchCount, int? FreeHeap, int? FreePsram, string? LastDisplayAck);

public sealed record GatewayExpressionStatus(string Pose, string Result);
public sealed record GatewayPhysicalStatus(GatewayStatus Status, long LcdReactionsApplied,
    bool ExpressionsSupported, bool ExpressionReady, GatewayExpressionStatus? LastExpression);

// The only entry point on the dedicated TLS listener. The regular Host routes
// are never dispatched here. Local operator credentials are separate.
public sealed class DeviceGateway(GatewaySettings settings, SimulationService simulation, TimeProvider clock)
{
    private readonly object _gate = new();
    private readonly Guid _hostId = Guid.NewGuid();
    private GatewaySession? _active;
    private bool _accepting;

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
        if (!context.Request.IsHttps || context.Request.Path != "/device/v1/ws" || context.Request.QueryString.HasValue)
        { context.Response.StatusCode = 404; return; }
        if (context.Request.Headers.ContainsKey("Origin") || !settings.IsDevice(context.Request.Headers.Authorization))
        { context.Response.StatusCode = 401; return; }
        if (!context.WebSockets.IsWebSocketRequest)
        { context.Response.StatusCode = 400; return; }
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
            session = new(socket, ingress, id, simulation, clock, hello.ContractHash != GatewaySettings.WireRevision, hello.ContractHash == GatewaySettings.EffectsWireRevision);
            lock (_gate) { _active = session; }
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
        if (!HttpMethods.IsPost(context.Request.Method) || (context.Request.ContentLength ?? 0) != 0 ||
            context.Request.Headers.ContainsKey("Transfer-Encoding"))
        { context.Response.StatusCode = 400; return; }
        var path = context.Request.Path.Value ?? "";
        const string expressionPrefix = "/device/operator/expression/";
        var pose = path.StartsWith(expressionPrefix, StringComparison.Ordinal) ? path[expressionPrefix.Length..] : null;
        var action = path switch
        {
            "/device/operator/arm" => "arm",
            "/device/operator/stop" => "stop",
            "/device/operator/greet" => "greet",
            "/device/operator/dialog-on" => "dialog-on",
            "/device/operator/dialog-off" => "dialog-off",
            _ => ExpressionExchange.IsPose(pose) ? "expression" : null
        };
        if (action is null) { context.Response.StatusCode = 404; return; }
        // Browser bridge actions are bound to the exact observed session. Legacy
        // authenticated CLI requests may omit the header; a supplied one is strict.
        Guid? expectedSession = null;
        if (context.Request.Headers.TryGetValue("X-KoKo-Session", out var sessionHeader))
        {
            if (sessionHeader.Count != 1 || !Guid.TryParseExact(sessionHeader[0], "D", out var session) || session == Guid.Empty)
            { context.Response.StatusCode = 400; return; }
            expectedSession = session;
        }
        if (action is "expression" or "dialog-on" or "dialog-off" && expectedSession is null)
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
                _ => false
            });
        }
        context.Response.StatusCode = accepted ? 202 : 409;
        await context.Response.WriteAsJsonAsync(new { accepted }, context.RequestAborted);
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
