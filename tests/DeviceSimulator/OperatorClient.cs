using System.Net;
using System.Net.Http.Headers;
using System.Text.Json;

// The same loopback operator API that Studio uses.
internal sealed class OperatorClient : IDisposable
{
    private readonly HttpClient _http;

    internal OperatorClient(RunFolder run)
    {
        _http = new HttpClient(new HttpClientHandler { UseProxy = false })
        { BaseAddress = new($"http://127.0.0.1:{run.OperatorPort}/device/operator/"), Timeout = TimeSpan.FromSeconds(5) };
        _http.DefaultRequestHeaders.Authorization = new AuthenticationHeaderValue("Bearer", run.OperatorToken);
    }

    internal Task<JsonElement?> Overview(CancellationToken token) => Read("capabilities", token);
    internal Task<JsonElement?> Physical(CancellationToken token) => Read("physical-status", token);

    private async Task<JsonElement?> Read(string path, CancellationToken token)
    {
        try
        {
            using var json = JsonDocument.Parse(await _http.GetByteArrayAsync(path, token));
            return json.RootElement.Clone();
        }
        catch (HttpRequestException) { return null; }
    }

    // Null when accepted, otherwise the reason.
    internal async Task<string?> Post(string action, Guid session, CancellationToken token)
    {
        using var response = await Send(HttpMethod.Post, action, session, token);
        if (response.StatusCode == HttpStatusCode.Accepted) return null;
        using var json = JsonDocument.Parse(await response.Content.ReadAsByteArrayAsync(token));
        return json.RootElement.TryGetProperty("reason", out var reason) ? reason.GetString() : "refused";
    }

    internal async Task<byte[]?> Snapshot(Guid session, CancellationToken token)
    {
        using var response = await Send(HttpMethod.Get, "camera/snapshot", session, token);
        return response.StatusCode == HttpStatusCode.OK ? await response.Content.ReadAsByteArrayAsync(token) : null;
    }

    private async Task<HttpResponseMessage> Send(HttpMethod method, string path, Guid session, CancellationToken token)
    {
        using var request = new HttpRequestMessage(method, path);
        request.Headers.Add("X-Companion-Session", session.ToString("D"));
        return await _http.SendAsync(request, token);
    }

    public void Dispose() => _http.Dispose();
}
