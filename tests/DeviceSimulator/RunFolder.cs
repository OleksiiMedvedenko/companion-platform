using System.Diagnostics;
using System.Net;
using System.Net.Security;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Text;
using System.Text.Json;

// Throwaway identity of one run: a CA that never enters the OS trust store, one
// loopback certificate and random tokens. The folder is removed at exit.
internal sealed class RunFolder : IDisposable
{
    private const string Prefix = "companion-simulator-";
    private readonly X509Certificate2 _root;
    internal string Path { get; }
    internal string GatewayConfig => System.IO.Path.Combine(Path, "gateway.json");
    internal string OperatorConfig => System.IO.Path.Combine(Path, "operator.json");
    internal Guid DeviceId { get; } = Guid.NewGuid();
    internal string DeviceToken { get; } = Secret();
    internal string OperatorToken { get; } = Secret();
    internal int OperatorPort { get; }
    internal int DevicePort { get; }

    internal RunFolder(string temp, int operatorPort, int devicePort)
    {
        (OperatorPort, DevicePort) = (operatorPort, devicePort);
        RemoveAbandoned(temp);
        using var rootKey = ECDsa.Create(ECCurve.NamedCurves.nistP256);
        var rootRequest = new CertificateRequest("CN=Companion simulator CA", rootKey, HashAlgorithmName.SHA256);
        rootRequest.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, false, 0, true));
        rootRequest.CertificateExtensions.Add(new X509KeyUsageExtension(X509KeyUsageFlags.KeyCertSign | X509KeyUsageFlags.CrlSign, true));
        var now = DateTimeOffset.UtcNow;
        using var root = rootRequest.CreateSelfSigned(now.AddMinutes(-5), now.AddDays(1));
        // The CA key is dropped here. Only its public part is needed for pinning.
        _root = X509CertificateLoader.LoadCertificate(root.RawData);
        using var leafKey = ECDsa.Create(ECCurve.NamedCurves.nistP256);
        var leafRequest = new CertificateRequest("CN=Companion simulator loopback", leafKey, HashAlgorithmName.SHA256);
        var names = new SubjectAlternativeNameBuilder();
        names.AddIpAddress(IPAddress.Loopback);
        leafRequest.CertificateExtensions.Add(names.Build());
        leafRequest.CertificateExtensions.Add(new X509BasicConstraintsExtension(false, false, 0, true));
        leafRequest.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(new OidCollection { new("1.3.6.1.5.5.7.3.1") }, false));
        using var issued = leafRequest.Create(root, now.AddMinutes(-4), now.AddHours(23), RandomNumberGenerator.GetBytes(16));
        using var leaf = issued.CopyWithPrivateKey(leafKey);

        Path = System.IO.Path.Combine(temp, $"{Prefix}{Environment.ProcessId}-{Convert.ToHexStringLower(RandomNumberGenerator.GetBytes(4))}");
        Directory.CreateDirectory(Path);
        var password = Secret();
        var pfx = System.IO.Path.Combine(Path, "gateway.pfx");
        File.WriteAllBytes(pfx, leaf.Export(X509ContentType.Pkcs12, password));
        // "simulated" makes the Host mark every status and refuse any LAN address.
        File.WriteAllText(GatewayConfig, JsonSerializer.Serialize(new
        {
            simulated = true, deviceAddress = "127.0.0.1", operatorPort, devicePort, deviceId = DeviceId, deviceTokenSha256 = Digest(DeviceToken),
            operatorTokenSha256 = Digest(OperatorToken), certificatePfx = pfx, certificatePassword = password
        }));
        File.WriteAllText(OperatorConfig, JsonSerializer.Serialize(new { operatorToken = OperatorToken }));
    }

    internal bool Trusts(X509Certificate? certificate, SslPolicyErrors errors)
    {
        if (certificate is null || (errors & (SslPolicyErrors.RemoteCertificateNameMismatch | SslPolicyErrors.RemoteCertificateNotAvailable)) != 0) return false;
        using var leaf = X509CertificateLoader.LoadCertificate(certificate.GetRawCertData());
        using var chain = new X509Chain();
        chain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
        chain.ChainPolicy.CustomTrustStore.Add(_root);
        chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck; // throwaway CA without a revocation service
        chain.ChainPolicy.DisableCertificateDownloads = true;
        chain.ChainPolicy.ApplicationPolicy.Add(new Oid("1.3.6.1.5.5.7.3.1"));
        return chain.Build(leaf);
    }

    // Leftovers of a killed run. Only folders of this tool whose process is gone.
    private static void RemoveAbandoned(string temp)
    {
        foreach (var folder in Directory.EnumerateDirectories(temp, Prefix + "*"))
        {
            var parts = System.IO.Path.GetFileName(folder)[Prefix.Length..].Split('-');
            if (parts.Length != 2 || !int.TryParse(parts[0], out var owner)) continue;
            try { using var process = Process.GetProcessById(owner); }
            catch (ArgumentException) { Remove(folder); }
        }
    }

    private static void Remove(string folder)
    {
        for (var attempt = 0; attempt < 20; attempt++)
        {
            try { Directory.Delete(folder, true); return; }
            catch (DirectoryNotFoundException) { return; }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { Thread.Sleep(100); }
        }
        Console.WriteLine($"Could not remove {folder}. Delete it by hand; it holds only throwaway test data.");
    }

    private static string Secret() => Convert.ToHexStringLower(RandomNumberGenerator.GetBytes(32));
    private static string Digest(string token) => Convert.ToHexStringLower(SHA256.HashData(Encoding.ASCII.GetBytes(token)));

    public void Dispose()
    {
        Remove(Path);
        _root.Dispose();
    }
}
