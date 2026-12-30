using System.Diagnostics;
using System.Text;
using System.Text.Json;

namespace Companion.Host.Context;

public interface IEncyclopedia
{
    bool Available { get; }

    // Null means that the search itself failed. An empty list means that nothing was found.
    Task<IReadOnlyList<string>?> FindAsync(string query, string question, CancellationToken cancellationToken);
}

// A local worker over a downloaded Wikipedia. The query never leaves the computer.
public sealed class LocalEncyclopedia(ILogger<LocalEncyclopedia> logger) : IEncyclopedia, IDisposable
{
    private readonly string? _data = Environment.GetEnvironmentVariable("COMPANION_WIKI_DATA");
    private readonly string _worker = Path.Combine(AppContext.BaseDirectory, "offline-wiki.py");
    private readonly SemaphoreSlim _slot = new(1, 1);
    private Process? _process;

    private string Python => Path.Combine(_data!, "env", "Scripts", "python.exe");
    private string Archive => Path.Combine(_data!, "uk-mini.zim");
    public bool Available => _data is not null && File.Exists(_worker) && File.Exists(Python) && File.Exists(Archive);

    public async Task<IReadOnlyList<string>?> FindAsync(string query, string question, CancellationToken cancellationToken)
    {
        if (!Available || query.Length is < 1 or > 80) return null;
        await _slot.WaitAsync(cancellationToken);
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        timeout.CancelAfter(TimeSpan.FromSeconds(5));
        try
        {
            if (_process is null || _process.HasExited) await StartAsync(timeout.Token);
            await _process!.StandardInput.WriteLineAsync(JsonSerializer.Serialize(new { query, question }).AsMemory(), timeout.Token);
            await _process.StandardInput.FlushAsync(timeout.Token);
            var line = await _process.StandardOutput.ReadLineAsync(timeout.Token);
            if (line is null || line.Length > 64 * 1024) throw new IOException("Invalid worker response.");
            return Parse(line);
        }
        catch (Exception exception) when (exception is System.ComponentModel.Win32Exception or IOException
            or InvalidOperationException or OperationCanceledException or JsonException)
        {
            StopWorker();
            cancellationToken.ThrowIfCancellationRequested();
            logger.LogWarning("Offline encyclopedia is unavailable ({Reason}).", exception.GetType().Name);
            return null;
        }
        finally { _slot.Release(); }
    }

    internal static IReadOnlyList<string>? Parse(string line)
    {
        using var json = JsonDocument.Parse(line);
        if (json.RootElement.ValueKind != JsonValueKind.Object
            || !json.RootElement.TryGetProperty("notes", out var notes) || notes.ValueKind != JsonValueKind.Array) return null;
        return notes.EnumerateArray().Where(note => note.ValueKind == JsonValueKind.String)
            .Select(note => note.GetString()!).Where(note => note.Length is > 0 and <= 1000).Take(3).ToArray();
    }

    private async Task StartAsync(CancellationToken token)
    {
        StopWorker();
        var start = new ProcessStartInfo(Python)
        {
            UseShellExecute = false, CreateNoWindow = true,
            RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true,
            StandardInputEncoding = new UTF8Encoding(false), StandardOutputEncoding = Encoding.UTF8
        };
        foreach (var arg in new[] { "-I", "-B", _worker, Archive }) start.ArgumentList.Add(arg);
        _process = Process.Start(start) ?? throw new IOException("The worker did not start.");
        _ = DrainErrorsAsync(_process);
        if (await _process.StandardOutput.ReadLineAsync(token) != "READY") throw new IOException("The worker is not ready.");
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
