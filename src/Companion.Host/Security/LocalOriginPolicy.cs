using System.Net;

namespace Companion.Host.Security;

public static class LocalOriginPolicy
{
    public static bool Allows(IPAddress? remoteAddress, string origin, bool development) =>
        remoteAddress is not null && IPAddress.IsLoopback(remoteAddress) &&
        ((origin is "" or "http://127.0.0.1:5080" or "http://localhost:5080") ||
            (development && (origin is "http://127.0.0.1:5173" or "http://127.0.0.1:4173")));
}
