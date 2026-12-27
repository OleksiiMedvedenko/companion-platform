using System.Diagnostics;
using System.Text;

namespace Companion.Host.Voice;

public sealed class LocalPiperVoice
{
    private readonly string? _python = Environment.GetEnvironmentVariable("COMPANION_PIPER_PYTHON");
    private readonly Dictionary<string, string?> _models = new(StringComparer.Ordinal)
    {
        ["uk-UA"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_MODEL_UK"),
        ["pl-PL"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_MODEL_PL"),
        ["en-US"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_MODEL_EN")
    };
    private readonly Dictionary<string, string> _names = new(StringComparer.Ordinal)
    {
        ["uk-UA"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_NAME_UK") ?? "Piper",
        ["pl-PL"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_NAME_PL") ?? "Piper",
        ["en-US"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_NAME_EN") ?? "Piper"
    };
    private readonly Dictionary<string, string> _speeds = new(StringComparer.Ordinal)
    {
        ["uk-UA"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_SPEED_UK") ?? "1.18",
        ["pl-PL"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_SPEED_PL") ?? "1",
        ["en-US"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_SPEED_EN") ?? "1"
    };
    private readonly Dictionary<string, string> _speakers = new(StringComparer.Ordinal)
    {
        ["uk-UA"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_SPEAKER_UK") ?? "-1",
        ["pl-PL"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_SPEAKER_PL") ?? "-1",
        ["en-US"] = Environment.GetEnvironmentVariable("COMPANION_PIPER_SPEAKER_EN") ?? "-1"
    };
    private readonly string _worker;
    private readonly SemaphoreSlim _slot = new(1, 1);

    public LocalPiperVoice(IHostEnvironment environment)
    {
        _worker = Path.GetFullPath(Path.Combine(environment.ContentRootPath, "..", "..", "scripts", "synthesize-piper.py"));
    }

    public string[] Locales => _models.Keys.Where(locale => ModelFor(locale) is not null).ToArray();
    public PiperVoiceInfo[] Voices => Locales.Select(locale => new PiperVoiceInfo(locale, _names[locale])).ToArray();

    private string? ModelFor(string locale) => File.Exists(_python) && File.Exists(_worker) &&
        _models.TryGetValue(locale, out var model) && model is not null &&
        File.Exists(model) && File.Exists(model + ".json") ? model : null;

    public async Task<byte[]?> SynthesizeAsync(string locale, string text, CancellationToken cancellationToken)
    {
        var model = ModelFor(locale);
        if (model is null || string.IsNullOrWhiteSpace(text) || text.Length > 600 ||
            !await _slot.WaitAsync(0, cancellationToken)) return null;

        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        timeout.CancelAfter(TimeSpan.FromSeconds(30));
        using var process = new Process();
        try
        {
            var start = new ProcessStartInfo(_python!)
            {
                UseShellExecute = false, CreateNoWindow = true,
                RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true,
                StandardInputEncoding = new UTF8Encoding(false)
            };
            foreach (var arg in new[] { "-I", "-B", _worker, model, locale, _speeds[locale], _speakers[locale] })
                start.ArgumentList.Add(arg);
            process.StartInfo = start;
            if (!process.Start()) return null;
            var errors = process.StandardError.BaseStream.CopyToAsync(Stream.Null, timeout.Token);
            await process.StandardInput.WriteAsync(text.AsMemory(), timeout.Token);
            process.StandardInput.Close();
            using var output = new MemoryStream();
            var buffer = new byte[8192];
            int count;
            while ((count = await process.StandardOutput.BaseStream.ReadAsync(buffer, timeout.Token)) > 0)
            {
                if (output.Length + count > 8 * 1024 * 1024) return null;
                output.Write(buffer, 0, count);
            }
            await process.WaitForExitAsync(timeout.Token);
            await errors;
            var wav = output.ToArray();
            return process.ExitCode == 0 && wav.Length >= 44 &&
                wav.AsSpan(0, 4).SequenceEqual("RIFF"u8) && wav.AsSpan(8, 4).SequenceEqual("WAVE"u8) ? wav : null;
        }
        catch (Exception exception) when (exception is System.ComponentModel.Win32Exception or IOException
            or InvalidOperationException or OperationCanceledException)
        {
            cancellationToken.ThrowIfCancellationRequested();
            return null;
        }
        finally
        {
            try { if (process.Id != 0 && !process.HasExited) process.Kill(entireProcessTree: true); }
            catch (InvalidOperationException) { }
            _slot.Release();
        }
    }
}

public sealed record PiperVoiceInfo(string Locale, string Name, string Engine = "Piper");
