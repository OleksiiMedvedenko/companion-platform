using System.Diagnostics;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using Companion.Application.Dialog;

namespace Companion.Host.Context;

public enum NormalizationDecision { Unchanged, Suggested, Ambiguous, Clarify }

public sealed record ContextResolution(string OriginalText, string? SuggestedText = null, string? UnknownTerm = null,
    IReadOnlyList<ContextEdit>? Edits = null, IReadOnlyList<ContextCandidate>? Alternatives = null)
{
    public NormalizationDecision Decision => UnknownTerm is not null ? NormalizationDecision.Clarify
        : Alternatives is { Count: > 0 } ? NormalizationDecision.Ambiguous
        : SuggestedText is not null ? NormalizationDecision.Suggested : NormalizationDecision.Unchanged;
}

public sealed record ContextEdit(string Source, string Candidate);
public sealed record ContextCandidate(string Text, IReadOnlyList<ContextEdit> Edits);

public interface IInputNormalizer
{
    Task<ContextResolution> ResolveAsync(AiDialogRequest request, CancellationToken cancellationToken);
}

public interface IWordCheck
{
    // Words that the dictionary of this language does not know. Empty when the check is not available.
    Task<IReadOnlyList<string>> FindUnknownAsync(string text, string locale, CancellationToken cancellationToken);
}

public sealed class LocalContextResolver(ILogger<LocalContextResolver> logger) : IInputNormalizer, IWordCheck, IHostedService, IDisposable
{
    private static readonly HashSet<string> ProtectedWords = new(StringComparer.OrdinalIgnoreCase)
    {
        "не", "ні", "nie", "not", "never", "don't", "don’t", "no",
        "сумно", "смішно", "smutno", "wesoło", "sad", "happy",
        "companion", "ollama", "com3"
    };
    private readonly string? _data = Environment.GetEnvironmentVariable("COMPANION_CONTEXT_DATA");
    private readonly string _worker = Path.Combine(AppContext.BaseDirectory, "contextual-text", "worker.py");
    private readonly SemaphoreSlim _slot = new(1, 1);
    private readonly CancellationTokenSource _lifetime = new();
    private Process? _process;
    private volatile bool _ready;
    private int _warming;
    private int _disposed;

    public Task StartAsync(CancellationToken cancellationToken)
    {
        ScheduleWarm();
        return Task.CompletedTask;
    }

    public async Task<ContextResolution> ResolveAsync(AiDialogRequest request, CancellationToken cancellationToken)
    {
        cancellationToken.ThrowIfCancellationRequested();
        if (!_ready) { ScheduleWarm(); return new(request.Text); }
        if (request.Text.Length is < 1 or > 600 || request.Locale is not ("uk-UA" or "pl-PL" or "en-US")
            || !await _slot.WaitAsync(0, cancellationToken)) return new(request.Text);
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken, _lifetime.Token);
        timeout.CancelAfter(TimeSpan.FromSeconds(8));
        try
        {
            if (_process is null || _process.HasExited) { StopWorker(); return new(request.Text); }
            var history = (request.History ?? []).TakeLast(3)
                .Where(turn => turn.User.Length <= 600 && turn.Assistant.Length <= 600)
                .Select(turn => new { user = turn.User, assistant = turn.Assistant });
            var lookup = DefinitionTerm(request.Text);
            if (lookup is not null && (request.History ?? []).Any(turn =>
                turn.User.Contains(lookup, StringComparison.OrdinalIgnoreCase))) lookup = null;
            var line = JsonSerializer.Serialize(new { text = request.Text, locale = request.Locale, history, lookup });
            await _process.StandardInput.WriteLineAsync(line.AsMemory(), timeout.Token);
            await _process.StandardInput.FlushAsync(timeout.Token);
            var response = await _process.StandardOutput.ReadLineAsync(timeout.Token);
            if (response is null || response.Length > 4096) { StopWorker(); return new(request.Text); }
            using var json = JsonDocument.Parse(response);
            if (json.RootElement.ValueKind != JsonValueKind.Object
                || !json.RootElement.TryGetProperty("edits", out var edits)
                || edits.ValueKind != JsonValueKind.Array || edits.GetArrayLength() > 2)
            { StopWorker(); return new(request.Text); }
            if (lookup is not null)
                return new(request.Text, UnknownTerm: edits.GetArrayLength() == 0 &&
                    json.RootElement.TryGetProperty("unknown", out var unknown) &&
                    unknown.ValueKind == JsonValueKind.True ? lookup : null);
            var proposals = new List<ContextEdit>();
            foreach (var edit in edits.EnumerateArray())
            {
                if (edit.ValueKind != JsonValueKind.Object || !edit.TryGetProperty("source", out var source)
                    || source.ValueKind != JsonValueKind.String || !edit.TryGetProperty("candidate", out var candidate)
                    || candidate.ValueKind != JsonValueKind.String) return new(request.Text);
                proposals.Add(new(source.GetString()!, candidate.GetString()!));
            }
            var suggested = ApplyEdits(request.Text, proposals);
            var alternatives = new List<ContextCandidate>();
            if (json.RootElement.TryGetProperty("tentative", out var tentative))
            {
                if (tentative.ValueKind != JsonValueKind.Array || tentative.GetArrayLength() > 8)
                    return new(request.Text);
                foreach (var item in tentative.EnumerateArray())
                {
                    if (item.ValueKind != JsonValueKind.Object || !item.TryGetProperty("source", out var source)
                        || source.ValueKind != JsonValueKind.String || !item.TryGetProperty("candidate", out var candidate)
                        || candidate.ValueKind != JsonValueKind.String) return new(request.Text);
                    var option = new ContextEdit(source.GetString()!, candidate.GetString()!);
                    var optionEdits = proposals.Append(option).ToArray();
                    var text = ApplyEdits(request.Text, optionEdits);
                    if (text != request.Text && text != suggested && alternatives.All(existing => existing.Text != text))
                        alternatives.Add(new(text, optionEdits));
                }
            }
            return new(request.Text, suggested == request.Text ? null : suggested,
                Edits: suggested == request.Text ? null : proposals, Alternatives: alternatives);
        }
        catch (Exception exception) when (exception is IOException or InvalidOperationException
            or OperationCanceledException or JsonException or System.ComponentModel.Win32Exception)
        {
            StopWorker();
            cancellationToken.ThrowIfCancellationRequested();
            return new(request.Text);
        }
        finally { _slot.Release(); }
    }

    public async Task<IReadOnlyList<string>> FindUnknownAsync(string text, string locale, CancellationToken cancellationToken)
    {
        if (!_ready || text.Length is < 1 or > 600 || !await _slot.WaitAsync(0, cancellationToken)) return [];
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken, _lifetime.Token);
        timeout.CancelAfter(TimeSpan.FromSeconds(2));
        try
        {
            if (_process is null || _process.HasExited) { StopWorker(); return []; }
            await _process.StandardInput.WriteLineAsync(JsonSerializer.Serialize(new { text, locale, check = true }).AsMemory(), timeout.Token);
            await _process.StandardInput.FlushAsync(timeout.Token);
            var response = await _process.StandardOutput.ReadLineAsync(timeout.Token);
            if (response is null || response.Length > 4096) { StopWorker(); return []; }
            using var json = JsonDocument.Parse(response);
            return json.RootElement.ValueKind == JsonValueKind.Object
                && json.RootElement.TryGetProperty("unknownWords", out var words) && words.ValueKind == JsonValueKind.Array
                ? words.EnumerateArray().Where(word => word.ValueKind == JsonValueKind.String).Select(word => word.GetString()!).Take(5).ToArray() : [];
        }
        catch (Exception exception) when (exception is IOException or InvalidOperationException
            or OperationCanceledException or JsonException)
        {
            StopWorker();
            cancellationToken.ThrowIfCancellationRequested();
            return [];
        }
        finally { _slot.Release(); }
    }

    public static string? DefinitionTerm(string text)
    {
        if (text.Length > 100) return null;
        var match = Regex.Match(text.Trim(),
            @"^(?:(?:ти знаєш[,]? )?(?:що таке|що означає)|(?:czy wiesz[,]? )?co (?:to(?: jest)?|oznacza)|what (?:is(?: an?)?|does)) ([\p{L}]{5,32})(?: mean)?[.?! ]*$",
            RegexOptions.IgnoreCase | RegexOptions.CultureInvariant, TimeSpan.FromMilliseconds(100));
        return match.Success ? match.Groups[1].Value : null;
    }

    public static string ApplyEdits(string original, IReadOnlyList<ContextEdit> edits)
    {
        if (original.Length is < 1 or > 600 || edits.Count > 2
            || original.IndexOfAny(['`', '\\', '/', '_']) >= 0
            || Regex.IsMatch(original, @"\b[A-Z]{2,}[0-9]*\b", RegexOptions.CultureInvariant,
                TimeSpan.FromMilliseconds(100))) return original;
        var spans = new List<(int Start, int Length, string Candidate)>();
        foreach (var edit in edits)
        {
            if (edit.Source.Length is < 1 or > 40 || edit.Candidate.Length is < 1 or > 40
                || !edit.Source.All(IsSafeLetter) || !edit.Candidate.All(IsSafeLetter)
                || HasProtectedWord(edit.Source) || HasProtectedWord(edit.Candidate)
                || (Distance(edit.Source, edit.Candidate) > 2 && !IsDetachedEnding(edit)
                    && !IsPlausibleLongTypo(edit))) return original;
            var pattern = @"(?<![\p{L}\p{N}_])" + Regex.Escape(edit.Source) + @"(?![\p{L}\p{N}_])";
            var matches = Regex.Matches(original, pattern, RegexOptions.CultureInvariant, TimeSpan.FromMilliseconds(100));
            if (matches.Count != 1) return original;
            var match = matches[0];
            if (spans.Any(span => match.Index < span.Start + span.Length && match.Index + match.Length > span.Start))
                return original;
            spans.Add((match.Index, match.Length, edit.Candidate));
        }
        var result = original;
        foreach (var span in spans.OrderByDescending(span => span.Start))
            result = result.Remove(span.Start, span.Length).Insert(span.Start, span.Candidate);
        return result;
    }

    private static bool IsDetachedEnding(ContextEdit edit)
    {
        if (!edit.Source.EndsWith(" в", StringComparison.Ordinal)
            || edit.Source.Length is < 6 or > 18 || edit.Source[^3] is not ('у' or 'о')
            || edit.Candidate.Length != edit.Source.Length - 1
            || edit.Candidate[^1] != 'в' || edit.Candidate[^2] is not ('а' or 'и')) return false;
        var substitutions = 0;
        for (var i = 0; i < edit.Candidate.Length - 2; i++)
        {
            if (edit.Source[i] == edit.Candidate[i]) continue;
            if (edit.Source[i] is not ('о' or 'у') || edit.Candidate[i] != 'а' || ++substitutions > 1)
                return false;
        }
        return true;
    }

    private static bool IsPlausibleLongTypo(ContextEdit edit) =>
        edit.Source.Length >= 6 && edit.Candidate.Length >= 6
        && !edit.Source.Contains(' ') && !edit.Candidate.Contains(' ')
        && edit.Source.AsSpan(0, 3).SequenceEqual(edit.Candidate.AsSpan(0, 3))
        && Distance(edit.Source, edit.Candidate) == 3;

    private static bool IsSafeLetter(char c) => (char.IsLetter(c) && char.IsLower(c)) || c is ' ' or '\'' or '’';

    private static bool HasProtectedWord(string text) => Regex.Matches(text,
        @"[\p{L}]+(?:['’][\p{L}]+)?", RegexOptions.CultureInvariant, TimeSpan.FromMilliseconds(100))
        .Any(match => ProtectedWords.Contains(match.Value));

    private static int Distance(string a, string b)
    {
        var row = Enumerable.Range(0, b.Length + 1).ToArray();
        for (var i = 1; i <= a.Length; i++)
        {
            var diagonal = row[0];
            row[0] = i;
            for (var j = 1; j <= b.Length; j++)
            {
                var previous = row[j];
                row[j] = Math.Min(Math.Min(row[j] + 1, row[j - 1] + 1), diagonal + (a[i - 1] == b[j - 1] ? 0 : 1));
                diagonal = previous;
            }
        }
        return row[b.Length];
    }

    private void ScheduleWarm()
    {
        if (_data is null || !Path.IsPathFullyQualified(_data) || !string.Equals(Path.GetPathRoot(_data), @"D:\", StringComparison.OrdinalIgnoreCase)
            || _lifetime.IsCancellationRequested || Interlocked.CompareExchange(ref _warming, 1, 0) != 0)
            return;
        _ = Task.Run(async () =>
        {
            try
            {
                await _slot.WaitAsync(_lifetime.Token);
                try
                {
                    if (_ready) return;
                    StopWorker();
                    var python = Path.Combine(_data, "context-runtime", "Scripts", "python.exe");
                    if (!File.Exists(python) || !File.Exists(_worker))
                    {
                        logger.LogWarning("Context worker files are unavailable. Original text will be used.");
                        return;
                    }
                    var start = new ProcessStartInfo(python)
                    {
                        UseShellExecute = false, CreateNoWindow = true,
                        RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true,
                        StandardInputEncoding = new UTF8Encoding(false), StandardOutputEncoding = Encoding.UTF8
                    };
                    foreach (var arg in new[] { "-I", "-B", _worker, _data }) start.ArgumentList.Add(arg);
                    start.Environment["HF_HUB_OFFLINE"] = "1";
                    start.Environment["TRANSFORMERS_OFFLINE"] = "1";
                    start.Environment["HF_HUB_DISABLE_TELEMETRY"] = "1";
                    start.Environment["HF_HOME"] = Path.Combine(_data, "context-hf-cache");
                    start.Environment["OMP_NUM_THREADS"] = "4";
                    start.Environment["CUDA_VISIBLE_DEVICES"] = "-1";
                    start.Environment["TOKENIZERS_PARALLELISM"] = "false";
                    start.Environment["TEMP"] = Path.Combine(_data, "test-tmp");
                    start.Environment["TMP"] = Path.Combine(_data, "test-tmp");
                    _process = Process.Start(start);
                    if (_process is null) return;
                    _ = DrainErrorsAsync(_process);
                    using var timeout = CancellationTokenSource.CreateLinkedTokenSource(_lifetime.Token);
                    timeout.CancelAfter(TimeSpan.FromSeconds(90));
                    _ready = await _process.StandardOutput.ReadLineAsync(timeout.Token) == "READY";
                    if (!_ready)
                    {
                        StopWorker();
                        logger.LogWarning("Context worker exited before readiness. Original text will be used.");
                    }
                    else logger.LogInformation("Local context worker is ready.");
                }
                catch (Exception exception) when (exception is IOException or InvalidOperationException
                    or OperationCanceledException or System.ComponentModel.Win32Exception)
                {
                    StopWorker();
                    if (!_lifetime.IsCancellationRequested)
                        logger.LogWarning("Context worker could not start. Original text will be used.");
                }
                finally { _slot.Release(); }
            }
            catch (OperationCanceledException) { }
            finally { Interlocked.Exchange(ref _warming, 0); }
        });
    }

    private static async Task DrainErrorsAsync(Process process)
    {
        try { await process.StandardError.BaseStream.CopyToAsync(Stream.Null); }
        catch (Exception exception) when (exception is IOException or ObjectDisposedException or InvalidOperationException) { }
    }

    private void StopWorker()
    {
        _ready = false;
        var process = _process;
        _process = null;
        if (process is null) return;
        try { if (!process.HasExited) process.Kill(entireProcessTree: true); }
        catch (Exception exception) when (exception is InvalidOperationException or System.ComponentModel.Win32Exception) { }
        finally { process.Dispose(); }
    }

    public async Task StopAsync(CancellationToken cancellationToken)
    {
        _lifetime.Cancel();
        await _slot.WaitAsync(cancellationToken);
        try { StopWorker(); }
        finally { _slot.Release(); }
    }

    public void Dispose()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0) return;
        _lifetime.Cancel();
        StopWorker();
        _lifetime.Dispose();
    }
}
