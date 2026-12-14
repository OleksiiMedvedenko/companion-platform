using System.Net;
using Companion.Host.Security;
using Xunit;

namespace Companion.Tests.Host;

public sealed class LocalOriginPolicyTests
{
    [Theory]
    [InlineData("127.0.0.1", "", false, true)]
    [InlineData("127.0.0.1", "http://localhost:5080", false, true)]
    [InlineData("127.0.0.1", "http://127.0.0.1:5173", true, true)]
    [InlineData("127.0.0.1", "http://127.0.0.1:4173", true, true)]
    [InlineData("127.0.0.1", "http://127.0.0.1:5173", false, false)]
    [InlineData("127.0.0.1", "http://127.0.0.1:4173", false, false)]
    [InlineData("127.0.0.1", "http://127.0.0.1:5173.evil.example", true, false)]
    [InlineData("127.0.0.1", "null", true, false)]
    [InlineData("127.0.0.1", "https://example.com", true, false)]
    [InlineData("192.168.1.10", "http://127.0.0.1:5173", true, false)]
    public void AllowsOnlyKnownLocalOrigins(string address, string origin, bool development, bool expected)
    {
        Assert.Equal(expected, LocalOriginPolicy.Allows(IPAddress.Parse(address), origin, development));
    }

    [Fact]
    public void MissingRemoteAddressIsRejected()
    {
        Assert.False(LocalOriginPolicy.Allows(null, "", true));
    }
}
