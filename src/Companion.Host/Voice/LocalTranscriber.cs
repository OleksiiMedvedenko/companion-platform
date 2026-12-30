using System.Diagnostics;
using System.Text;
using System.Text.Json;

namespace Companion.Host.Voice;

public sealed class LocalTranscriber(IHostEnvironment environment) : IDisposable
{
    private readonly string? _data = Environment.GetEnvironmentVariable("COMPANION_STT_DATA");
    private readonly string _worker = Path.GetFullPath(Path.Combine(environment.ContentRootPath, "..", "..", "scripts", "transcribe-whisper.py"));
    private readonly SemaphoreSlim _slot = new(1, 1);
    private Process? _process;

    // The larger model on the graphics card when it is installed, otherwise the small one on the processor.
    private string Python => File.Exists(Path.Combine(_data!, "stt-gpu", "turbo", "model.bin"))
        && Path.Combine(_data!, "stt-gpu", "env", "Scripts", "python.exe") is var gpu && File.Exists(gpu)
            ? gpu : Path.Combine(_data!, "stt-runtime", "Scripts", "python.exe");

    public bool Available => _data is not null && File.Exists(_worker) && File.Exists(Python) &&
        File.Exists(Path.Combine(_data, "whisper-small", "model.bin")) &&
        File.Exists(Path.Combine(_data, "whisper-small", "tokenizer.json"));

    public async Task<Transcription?> TranscribeAsync(byte[] wav, string language, CancellationToken cancellationToken)
    {
        if (!Available || wav.Length is < 44 or > 480044 || language is not ("auto" or "uk" or "pl" or "en") ||
            !await _slot.WaitAsync(0, cancellationToken)) return null;
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        timeout.CancelAfter(TimeSpan.FromSeconds(60));
        try
        {
            if (!await EnsureReadyAsync(timeout.Token)) return null;
            var request = JsonSerializer.Serialize(new { language, wav = Convert.ToBase64String(wav) });
            await _process!.StandardInput.WriteLineAsync(request.AsMemory(), timeout.Token);
            await _process.StandardInput.FlushAsync(timeout.Token);
            var line = await _process.StandardOutput.ReadLineAsync(timeout.Token);
            if (line is null || line.Length > 8192) { StopWorker(); return null; }
            using var json = JsonDocument.Parse(line);
            if (json.RootElement.TryGetProperty("error", out var error))
                return error.ValueKind == JsonValueKind.String && error.GetString() == "language_uncertain"
                    ? new Transcription("", "", 0, "language_uncertain") : null;
            if (!json.RootElement.TryGetProperty("text", out var text) ||
                !json.RootElement.TryGetProperty("locale", out var locale) || locale.ValueKind != JsonValueKind.String ||
                !json.RootElement.TryGetProperty("confidence", out var confidence)) return null;
            var result = new Transcription(text.GetString() ?? "", locale.GetString() ?? "", confidence.GetDouble());
            return result.Text.Length <= 600 && result.Locale is "uk-UA" or "pl-PL" or "en-US" &&
                double.IsFinite(result.Confidence) && result.Confidence is >= 0 and <= 1 ? result : null;
        }
        catch (Exception exception) when (exception is System.ComponentModel.Win32Exception or IOException
            or InvalidOperationException or OperationCanceledException or JsonException or FormatException)
        {
            StopWorker();
            cancellationToken.ThrowIfCancellationRequested();
            return null;
        }
        finally { _slot.Release(); }
    }

    // Loads the model in advance, without any sound. The first phrase then does not wait for it.
    public async Task WarmAsync(CancellationToken cancellationToken)
    {
        if (!Available || _process is { HasExited: false } || !await _slot.WaitAsync(0, cancellationToken)) return;
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        timeout.CancelAfter(TimeSpan.FromSeconds(60));
        try { await EnsureReadyAsync(timeout.Token); }
        catch (Exception exception) when (exception is System.ComponentModel.Win32Exception or IOException
            or InvalidOperationException or OperationCanceledException) { StopWorker(); }
        finally { _slot.Release(); }
    }

    private async Task<bool> EnsureReadyAsync(CancellationToken token)
    {
        if (_process is { HasExited: false }) return true;
        StopWorker();
        var start = new ProcessStartInfo(Python)
        {
            UseShellExecute = false, CreateNoWindow = true,
            RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true,
            StandardInputEncoding = new UTF8Encoding(false), StandardOutputEncoding = Encoding.UTF8
        };
        foreach (var arg in new[] { "-I", "-B", _worker, _data! }) start.ArgumentList.Add(arg);
        var process = new Process { StartInfo = start };
        if (!process.Start()) { process.Dispose(); return false; }
        _process = process;
        _ = DrainErrorsAsync(process);
        if (await process.StandardOutput.ReadLineAsync(token) == "READY") return true;
        StopWorker();
        return false;
    }

    private static async Task DrainErrorsAsync(Process process)
    {
        try { await process.StandardError.BaseStream.CopyToAsync(Stream.Null); }
        catch (Exception exception) when (exception is IOException or ObjectDisposedException or InvalidOperationException) { }
    }

    private void StopWorker()
    {
        var process = _process;
        _process = null;
        if (process is null) return;
        try { if (!process.HasExited) process.Kill(entireProcessTree: true); }
        catch (InvalidOperationException) { }
        finally { process.Dispose(); }
    }

    public void Dispose() => StopWorker();
}

public sealed record Transcription(string Text, string Locale, double Confidence, string? Error = null);
