using System.Security.Authentication;
using Microsoft.AspNetCore.Server.Kestrel.Core;

namespace Companion.Host.Device;

public static class GatewayRouting
{
    public static void ListenDeviceGateway(this KestrelServerOptions options, int port, GatewaySettings settings)
    {
        options.Listen(settings.DeviceAddress, port, listener =>
        {
            listener.Protocols = HttpProtocols.Http1;
            listener.UseHttps(https =>
            {
                https.ServerCertificate = settings.Certificate;
                https.SslProtocols = SslProtocols.Tls12 | SslProtocols.Tls13;
            });
        });
    }

    public static void UseDeviceGateway(this WebApplication app, int devicePort, int operatorPort)
    {
        if (devicePort == operatorPort || devicePort <= 0 || operatorPort <= 0) throw new ArgumentOutOfRangeException(nameof(devicePort));
        app.UseWebSockets();
        app.Use(async (context, next) =>
        {
            var gateway = context.RequestServices.GetRequiredService<DeviceGateway>();
            // Never route gateway traffic to health, simulation, chat or Ollama.
            // The local socket port is trusted; Host/Origin/forwarded headers are not.
            if (context.Connection.LocalPort == devicePort)
            {
                await gateway.HandleAsync(context);
                return;
            }
            if (context.Request.Path.StartsWithSegments("/device"))
            {
                if (context.Connection.LocalPort == operatorPort && context.Request.Path.StartsWithSegments("/device/operator"))
                    await gateway.HandleOperatorAsync(context);
                else
                    context.Response.StatusCode = 404;
                return;
            }
            await next(context);
        });
    }
}
