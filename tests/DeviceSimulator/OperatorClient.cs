using System.Net;
using System.Net.Http.Headers;
using System.Net.Http.Json;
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

    // A line of conversation, as Studio sends it. The test provider answers.
    internal async Task<Guid> Chat(CancellationToken token)
    {
        var id = Guid.NewGuid();
        using var response = await _http.PostAsJsonAsync("/api/chat", new { v = 1, correlationId = id, text = "Hello", mode = "english", allowHumor = true }, token);
        response.EnsureSuccessStatusCode();
        return id;
    }

    internal async Task<byte[]?> Snapshot(Guid session, CancellationToken token)
    {
        using var response = await Send(HttpMethod.Get, "camera/snapshot", session, token);
        return response.StatusCode == HttpStatusCode.OK ? await response.Content.ReadAsByteArrayAsync(token) : null;
    }

    // The next picture of the live view, or null while there is none.
    internal async Task<(uint Number, byte[] Jpeg)?> Picture(Guid session, uint after, CancellationToken token)
    {
        using var response = await Send(HttpMethod.Get, "camera/frame", session, token, after);
        return response.StatusCode == HttpStatusCode.OK
            ? (uint.Parse(response.Headers.GetValues("X-Companion-Frame").Single()), await response.Content.ReadAsByteArrayAsync(token)) : null;
    }

    private async Task<HttpResponseMessage> Send(HttpMethod method, string path, Guid session, CancellationToken token, uint? after = null)
    {
        using var request = new HttpRequestMessage(method, path);
        if (after is { } known) request.Headers.Add("X-Companion-Frame", known.ToString());
        request.Headers.Add("X-Companion-Session", session.ToString("D"));
        return await _http.SendAsync(request, token);
    }

    public void Dispose() => _http.Dispose();
}
