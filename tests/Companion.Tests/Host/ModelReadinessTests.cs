using System.Net;
using Companion.Host.Providers;
using Xunit;

namespace Companion.Tests.Host;

public sealed class ModelReadinessTests
{
    private const string Listed = """{"models":[{"name":"qwen3:8b"}]}""", Empty = """{"models":[]}""";

    [Theory]
    [InlineData(Listed, Listed, "ready")]
    [InlineData(Empty, Listed, "notLoaded")]
    [InlineData(Empty, Empty, "missing")]
    [InlineData("{}", Listed, "offline")]
    [InlineData("not json", Listed, "offline")]
    [InlineData(null, Listed, "offline")]
    public async Task ReportsWhatOllamaLists(string? loaded, string installed, string expected)
    {
        using var readiness = new ModelReadiness(new(), new Handler(path => path == "/api/ps" ? loaded : installed));
        Assert.Equal(expected, await readiness.ReadAsync(TestContext.Current.CancellationToken));
    }

    [Fact]
    public async Task TestRepliesNeedNoModel()
    {
        using var readiness = new ModelReadiness(null, new Handler(_ => throw new InvalidOperationException()));
        Assert.Equal("test", await readiness.ReadAsync(TestContext.Current.CancellationToken));
    }

    private sealed class Handler(Func<string, string?> body) : HttpMessageHandler
    {
        protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellationToken) =>
            Task.FromResult(body(request.RequestUri!.AbsolutePath) is { } text
                ? new HttpResponseMessage(HttpStatusCode.OK) { Content = new StringContent(text) }
                : new HttpResponseMessage(HttpStatusCode.InternalServerError));
    }
}
