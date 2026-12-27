using System.Diagnostics;
using System.Text;
using System.Text.Json;

namespace Companion.Host.Voice;

public sealed class LocalHolosVoice : IDisposable
{
    private readonly string? _data = Environment.GetEnvironmentVariable("COMPANION_HOLOS_DATA");
    private readonly string _worker = Path.Combine(AppContext.BaseDirectory, "synthesize-holos.py");
    private readonly SemaphoreSlim _startup = new(1, 1);
    private readonly SemaphoreSlim _slot = new(1, 1);
    private Process? _process;

    public bool Available => _data is not null && File.Exists(_worker) &&
        File.Exists(Path.Combine(_data, "holos-runtime312", "Scripts", "python.exe")) &&
        File.Exists(Path.Combine(_data, "hf-cache", "hub", "models--patriotyk--HolosTTS", "snapshots",
            "5d40fbaa99e55ebd3359a161bc86728ffdbd5c5f", "onnx", "holos_onnx.json"));

    private async Task<bool> EnsureReadyAsync(CancellationToken token)
    {
        if (_process is null || _process.HasExited)
        {
            StopWorker();
            var start = new ProcessStartInfo(Path.Combine(_data!, "holos-runtime312", "Scripts", "python.exe"))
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
            if (await process.StandardOutput.ReadLineAsync(token) != "READY")
            {
                StopWorker();
                return false;
            }
        }
        return true;
    }

    public async Task<bool> PrepareAsync(CancellationToken cancellationToken)
    {
        if (!Available || !await _startup.WaitAsync(0, cancellationToken)) return false;
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        timeout.CancelAfter(TimeSpan.FromSeconds(45));
        try
        {
            return await EnsureReadyAsync(timeout.Token);
        }
        catch (Exception exception) when (exception is System.ComponentModel.Win32Exception or IOException
            or InvalidOperationException or OperationCanceledException)
        {
            StopWorker();
            cancellationToken.ThrowIfCancellationRequested();
            return false;
        }
        finally { _startup.Release(); }
    }

    public async Task<byte[]?> SynthesizeAsync(string text, CancellationToken cancellationToken)
    {
        if (!Available || string.IsNullOrWhiteSpace(text) || text.Length > 600 ||
            !await _slot.WaitAsync(0, cancellationToken)) return null;

        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        timeout.CancelAfter(TimeSpan.FromSeconds(45));
        var acquired = false;
        try
        {
            await _startup.WaitAsync(timeout.Token);
            acquired = true;
            if (!await EnsureReadyAsync(timeout.Token)) return null;

            var request = JsonSerializer.Serialize(new { text });
            await _process!.StandardInput.WriteLineAsync(request.AsMemory(), timeout.Token);
            await _process.StandardInput.FlushAsync(timeout.Token);
            var line = await _process.StandardOutput.ReadLineAsync(timeout.Token);
            if (line is null || line.Length > 12 * 1024 * 1024) { StopWorker(); return null; }
            using var json = JsonDocument.Parse(line);
            if (!json.RootElement.TryGetProperty("wav", out var encoded)) return null;
            var wav = Convert.FromBase64String(encoded.GetString() ?? "");
            return wav.Length is >= 44 and <= 8 * 1024 * 1024 &&
                wav.AsSpan(0, 4).SequenceEqual("RIFF"u8) && wav.AsSpan(8, 4).SequenceEqual("WAVE"u8) ? wav : null;
        }
        catch (Exception exception) when (exception is System.ComponentModel.Win32Exception or IOException
            or InvalidOperationException or OperationCanceledException or JsonException or FormatException)
        {
            if (acquired) StopWorker();
            cancellationToken.ThrowIfCancellationRequested();
            return null;
        }
        finally
        {
            if (acquired) _startup.Release();
            _slot.Release();
        }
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
