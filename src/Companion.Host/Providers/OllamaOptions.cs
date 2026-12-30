namespace Companion.Host.Providers;

public sealed record OllamaOptions
{
    public string BaseUrl { get; init; } = "http://127.0.0.1:11434";
    public string Model { get; init; } = "qwen3:8b";
    public int TimeoutSeconds { get; init; } = 30;
    // How many layers of the model go to the GPU. Without it Ollama fills the memory that the voice also needs.
    public int? GpuLayers { get; init; }
    // The same model file served by llama.cpp, which splits it better between the GPU and the processor.
    public bool LlamaServer { get; init; }
    public string? ApiKey { get; init; }

    public Uri Validate()
    {
        if (!Uri.TryCreate(BaseUrl, UriKind.Absolute, out var uri)
            || uri.Scheme != Uri.UriSchemeHttp || uri.Host != "127.0.0.1"
            || uri.AbsolutePath != "/" || uri.UserInfo.Length != 0
            || uri.Query.Length != 0 || uri.Fragment.Length != 0)
        {
            throw new InvalidOperationException("Ollama requires a literal IPv4 loopback HTTP base URL.");
        }

        if (Model is not ("qwen3:8b" or "qwen3:4b" or "qwen3.5:9b" or "gemma3:12b" or "aya-expanse:8b"
                or "gemma4:26b-a4b-it-qat")
            || TimeoutSeconds is < 1 or > 30 || GpuLayers is < 0 or > 99)
        {
            throw new InvalidOperationException("Ollama requires an approved local model and a deadline of 1–30 seconds.");
        }

        return uri;
    }
}
