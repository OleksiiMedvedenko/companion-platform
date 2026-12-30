using System.Text.Json;

namespace Companion.Host.Providers;

// Reads whether the local model can answer now. It never loads the model or sends text.
public sealed class ModelReadiness(OllamaOptions? options, HttpMessageHandler? handler = null) : IDisposable
{
    public const string Test = "test", Ready = "ready", NotLoaded = "notLoaded", Missing = "missing", Offline = "offline";
    private readonly HttpClient _client = new(handler ?? new SocketsHttpHandler
    {
        AllowAutoRedirect = false,
        UseProxy = false,
        UseCookies = false
    })
    { Timeout = TimeSpan.FromSeconds(1.5), MaxResponseContentBufferSize = 262_144 };

    public async Task<string> ReadAsync(CancellationToken cancellationToken)
    {
        if (options is null) return Test;
        try
        {
            var address = options.Validate();
            if (options.LlamaServer)
            {
                using var health = await _client.GetAsync(new Uri(address, "health"), cancellationToken);
                return health.IsSuccessStatusCode ? Ready
                    : health.StatusCode == System.Net.HttpStatusCode.ServiceUnavailable ? NotLoaded : Offline;
            }
            if (await ListsModel(new Uri(address, "api/ps"), options.Model, cancellationToken)) return Ready;
            return await ListsModel(new Uri(address, "api/tags"), options.Model, cancellationToken) ? NotLoaded : Missing;
        }
        catch (Exception error) when (error is HttpRequestException or JsonException or KeyNotFoundException or InvalidOperationException
            || (error is OperationCanceledException && !cancellationToken.IsCancellationRequested))
        {
            return Offline;
        }
    }

    private async Task<bool> ListsModel(Uri address, string model, CancellationToken cancellationToken)
    {
        using var json = JsonDocument.Parse(await _client.GetByteArrayAsync(address, cancellationToken));
        return json.RootElement.GetProperty("models").EnumerateArray()
            .Any(item => item.GetProperty("name").GetString() == model);
    }

    public void Dispose() => _client.Dispose();
}
