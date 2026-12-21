using System.Net.Http.Json;
using System.Text.Json;
using System.Text.RegularExpressions;
using Companion.Application.Dialog;

sealed record RepairResult(string Text, string Reason);

static class TranscriptRepair
{
    private static readonly Regex Words = new(@"[\p{L}\p{M}\p{N}_]+(?:['’][\p{L}\p{M}]+)*",
        RegexOptions.CultureInvariant, TimeSpan.FromMilliseconds(100));

    public static async Task<RepairResult> ProposeAsync(string url, string model, AiDialogRequest request,
        CancellationToken token)
    {
        var original = request.Text;
        if (original.Length is < 1 or > 600 || original.Contains('`') || original.Contains("://", StringComparison.Ordinal)
            || original.Contains('\\') || original.Contains('/'))
            return new(original, "protected-text");

        using var client = new HttpClient(new SocketsHttpHandler
            { UseProxy = false, AllowAutoRedirect = false, UseCookies = false })
            { Timeout = Timeout.InfiniteTimeSpan };
        var schema = new
        {
            type = "object", additionalProperties = false, required = new[] { "text" },
            properties = new { text = new { type = "string", minLength = 1, maxLength = 600 } }
        };
        var body = new
        {
            model, stream = false, think = false, format = schema,
            messages = new object[]
            {
                new { role = "system", content = "Correct only obvious spelling or speech transcription errors in the user's text. Use the supplied conversation for context. Preserve meaning, names, code, punctuation and wording. If uncertain, leave the text unchanged. Return JSON with text only." },
                new { role = "user", content = JsonSerializer.Serialize(new
                    { locale = request.Locale, history = request.History, text = original }) }
            },
            options = new { num_ctx = 4096, num_predict = 256, temperature = 0.1 },
            keep_alive = "5m"
        };
        try
        {
            using var messageRequest = new HttpRequestMessage(HttpMethod.Post, new Uri(new Uri(url), "/api/chat"))
                { Content = JsonContent.Create(body) };
            using var response = await client.SendAsync(messageRequest, HttpCompletionOption.ResponseHeadersRead, token);
            if (!response.IsSuccessStatusCode || response.Content.Headers.ContentLength > 32768)
                return new(original, "service-error");
            await using var stream = await response.Content.ReadAsStreamAsync(token);
            var bytes = new byte[32769];
            var count = await stream.ReadAtLeastAsync(bytes.AsMemory(), bytes.Length, false, token);
            if (count > 32768) return new(original, "invalid-response");
            using var envelope = JsonDocument.Parse(bytes.AsMemory(0, count));
            var root = envelope.RootElement;
            if (root.ValueKind != JsonValueKind.Object
                || !root.TryGetProperty("done", out var done) || done.ValueKind != JsonValueKind.True
                || !root.TryGetProperty("message", out var message)
                || message.ValueKind != JsonValueKind.Object
                || !message.TryGetProperty("content", out var content)
                || content.ValueKind != JsonValueKind.String)
                return new(original, "invalid-response");
            using var payload = JsonDocument.Parse(content.GetString()!);
            if (payload.RootElement.ValueKind != JsonValueKind.Object
                || payload.RootElement.EnumerateObject().Count() != 1
                || !payload.RootElement.TryGetProperty("text", out var text)
                || text.ValueKind != JsonValueKind.String)
                return new(original, "invalid-response");
            return Validate(original, text.GetString()!);
        }
        catch (Exception exception) when (exception is HttpRequestException or JsonException or IOException)
        {
            return new(original, "service-error");
        }
    }

    public static RepairResult Validate(string original, string proposed)
    {
        if (original == proposed) return new(original, "unchanged");
        if (proposed.Length is < 1 or > 600) return new(original, "rejected-length");
        var before = Words.Matches(original);
        var after = Words.Matches(proposed);
        if (before.Count == 0 || before.Count != after.Count
            || Words.Replace(original, "#") != Words.Replace(proposed, "#"))
            return new(original, "rejected-structure");
        var edits = 0;
        for (var i = 0; i < before.Count; i++)
        {
            var a = before[i].Value;
            var b = after[i].Value;
            if (a == b) continue;
            if (a.Any(c => char.IsDigit(c) || c == '_') || b.Any(c => char.IsDigit(c) || c == '_')
                || a.Skip(1).Any(char.IsUpper) || b.Skip(1).Any(char.IsUpper)
                || char.IsUpper(a[0]) || char.IsUpper(b[0]))
                return new(original, "rejected-identifier");
            var distance = Distance(a.ToLowerInvariant(), b.ToLowerInvariant());
            edits += distance;
            if (distance > 2 || edits > Math.Max(2, original.Length / 15))
                return new(original, "rejected-distance");
        }
        return new(proposed, "accepted");
    }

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
                row[j] = Math.Min(Math.Min(row[j] + 1, row[j - 1] + 1),
                    diagonal + (a[i - 1] == b[j - 1] ? 0 : 1));
                diagonal = previous;
            }
        }
        return row[b.Length];
    }
}
