using System.Net;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Text;
using System.Text.Json;
using Microsoft.Extensions.Primitives;

namespace Companion.Host.Device;

// Explicit, private configuration. Never include the file contents in diagnostics.
public sealed class GatewaySettings : IDisposable
{
    public const string WireRevision = "8110565515802933e8861006a314b6aae7e779f6a713ebbd369563618fc3c4bd";
    public const string ExpressionWireRevision = "cf39e9aef47d6abdab571885a8b2126b1f20e37987de3bf91a8d1fca2bcea82f";
    public const string EffectsWireRevision = "c1acc4a552fc41d3cfe0048d74710f01ef07eaaa3594af8eb76e64153a5fc097";
    // The image on the robot since 2026-12-29: no feelings in its report, no crying.
    // Remove once no robot runs it.
    public const string PreviousCapabilityWireRevision = "0687927d04739ad56853739118f9a5921eece8cd3889f8f3c8db45a5878e7761";
    // Candidate of contracts/device/v2-capabilities. Not frozen; changes with every contract edit.
    public const string CapabilityWireRevision = "edea420ce7a6de18246cd44b427cb33a6542c191c2f70090b132373f88f5a9ca";
    public static bool SupportsRevision(string revision) => revision is WireRevision or ExpressionWireRevision or
        EffectsWireRevision or PreviousCapabilityWireRevision or CapabilityWireRevision;
    public static bool HasCapabilities(string revision) => revision is PreviousCapabilityWireRevision or CapabilityWireRevision;
    public static bool HasFeelings(string revision) => revision is CapabilityWireRevision;
    private readonly byte[] _deviceDigest, _operatorDigest;
    public Guid DeviceId { get; }
    public X509Certificate2 Certificate { get; }
    public IPAddress DeviceAddress { get; }
    // Set only by the generated simulator configuration, never by a device.
    public bool Simulated { get; }
    public int OperatorPort { get; private init; } = 5080;
    public int DevicePort { get; private init; } = 5081;

    public GatewaySettings(Guid deviceId, byte[] deviceDigest, byte[] operatorDigest, X509Certificate2 certificate, IPAddress? deviceAddress = null,
        bool simulated = false)
    {
        if (deviceId == Guid.Empty || deviceDigest.Length != 32 || operatorDigest.Length != 32 ||
            CryptographicOperations.FixedTimeEquals(deviceDigest, operatorDigest) || !certificate.HasPrivateKey ||
            DateTime.UtcNow < certificate.NotBefore.ToUniversalTime() || DateTime.UtcNow >= certificate.NotAfter.ToUniversalTime())
            throw new InvalidOperationException("Invalid device gateway configuration.");
        DeviceAddress = ParseDeviceAddress((deviceAddress ?? IPAddress.Loopback).ToString());
        if (simulated && !DeviceAddress.Equals(IPAddress.Loopback))
            throw new InvalidOperationException("A simulated gateway is loopback only.");
        Simulated = simulated;
        DeviceId = deviceId;
        _deviceDigest = (byte[])deviceDigest.Clone();
        _operatorDigest = (byte[])operatorDigest.Clone();
        Certificate = certificate;
    }

    public bool IsDevice(StringValues authorization) => Matches(authorization, _deviceDigest);
    public bool IsOperator(StringValues authorization) => Matches(authorization, _operatorDigest);

    private static bool Matches(StringValues authorization, byte[] digest)
    {
        // 32 random bytes, encoded as 64 lower-case hex characters. No URL tokens.
        var text = authorization.Count == 1 ? authorization[0] : null;
        if (text is null || text.Length != 71 || !text.StartsWith("Bearer ", StringComparison.Ordinal)) return false;
        var token = text.AsSpan(7);
        foreach (var c in token)
            if (c is not (>= '0' and <= '9' or >= 'a' and <= 'f')) return false;
        return CryptographicOperations.FixedTimeEquals(SHA256.HashData(Encoding.ASCII.GetBytes(text[7..])), digest);
    }

    // Default remains loopback. A separately reviewed private config can select
    // exactly one RFC1918 IPv4 interface. No wildcard, DNS or public listener.
    public static IPAddress ParseDeviceAddress(string text)
    {
        if (!IPAddress.TryParse(text, out var address) ||
            address.AddressFamily != System.Net.Sockets.AddressFamily.InterNetwork || address.ToString() != text)
            throw new FormatException("Invalid gateway bind address.");
        var bytes = address.GetAddressBytes();
        if (!address.Equals(IPAddress.Loopback) && bytes[0] != 10 &&
            !(bytes[0] == 172 && bytes[1] is >= 16 and <= 31) &&
            !(bytes[0] == 192 && bytes[1] == 168))
            throw new FormatException("Gateway bind must be loopback or private IPv4.");
        return address;
    }

    // No environment variable -> no certificate loading and no gateway listener.
    public static GatewaySettings? Load(string? path)
    {
        if (string.IsNullOrEmpty(path)) return null;
        try
        {
            if (!Path.IsPathFullyQualified(path) || new FileInfo(path).Length > 4096) throw new FormatException();
            using var json = JsonDocument.Parse(File.ReadAllBytes(path));
            var root = json.RootElement;
            var device = root.GetProperty("deviceId").GetGuid();
            var deviceDigest = Convert.FromHexString(root.GetProperty("deviceTokenSha256").GetString()!);
            var operatorDigest = Convert.FromHexString(root.GetProperty("operatorTokenSha256").GetString()!);
            var pfx = root.GetProperty("certificatePfx").GetString()!;
            if (!Path.IsPathFullyQualified(pfx)) throw new FormatException();
            var password = root.GetProperty("certificatePassword").GetString();
            var address = root.TryGetProperty("deviceAddress", out var bind)
                ? ParseDeviceAddress(bind.GetString() ?? throw new FormatException()) : IPAddress.Loopback;
            var simulated = root.TryGetProperty("simulated", out var marker) && marker.GetBoolean();
            var operatorPort = Port(root, "operatorPort", 5080, simulated);
            var devicePort = Port(root, "devicePort", 5081, simulated);
            if (operatorPort == devicePort) throw new FormatException();
            var cert = X509CertificateLoader.LoadPkcs12FromFile(pfx, password);
            try
            {
                return new(device, deviceDigest, operatorDigest, cert, address, simulated)
                { OperatorPort = operatorPort, DevicePort = devicePort };
            }
            catch { cert.Dispose(); throw; }
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException or
                                     FormatException or ArgumentException or CryptographicException or
                                     KeyNotFoundException or InvalidOperationException)
        {
            // Avoid leaking configuration paths, contents or certificate secrets.
            throw new InvalidOperationException("Device gateway private configuration is invalid.");
        }
    }

    // Only a loopback simulator may move the ports, so checks can run beside a real Host.
    private static int Port(JsonElement root, string name, int fallback, bool simulated)
    {
        if (!root.TryGetProperty(name, out var value)) return fallback;
        return simulated && value.TryGetInt32(out var port) && port is >= 1024 and <= 65535 ? port : throw new FormatException();
    }

    public void Dispose() => Certificate.Dispose();
}
