using System.Net.Http.Json;
using System.Text.Json;
using Companion.Application.Dialog;

sealed record Interpretation(string Mode, string Meaning, string Quote);

static class ContextInterpreter
{
    public static async Task<Interpretation> InterpretAsync(string url, string model,
        AiDialogRequest request, CancellationToken token, bool paraphrase = false)
    {
        var fallback = new Interpretation("direct", "", "");
        object schema = new
        {
            type = "object", additionalProperties = false,
            required = new[] { "mode", "meaning", "quote" },
            properties = new
            {
                mode = new { type = "string", @enum = new[] { "direct", "context", "clarify" } },
                meaning = new { type = "string", maxLength = 240 },
                quote = new { type = "string", maxLength = 80 }
            }
        };
        if (paraphrase)
            schema = new
            {
                type = "object", additionalProperties = false, required = new[] { "meaning" },
                properties = new { meaning = new { type = "string", minLength = 1, maxLength = 240 } }
            };
        var messages = new List<object>
        {
            new { role = "system", content = (paraphrase ? """
                State in one short sentence what the user is asking for.
                Use the conversation to understand likely typos and incomplete
                speech. Preserve technical names and identifiers. If a word
                cannot be understood, say what is uncertain without inventing
                a meaning. Do not answer the request. Return the specified JSON.
                """ : """
                Interpret the user's latest message using the recent conversation.
                Use direct for clear messages. Use context when a likely typo or
                transcription error has a clear intended request. Give a brief
                paraphrase of that request in the requested language. Use clarify
                when the intended request remains ambiguous. Quote the exact
                unclear text if possible. Preserve names, code and identifiers.
                Never invent a topic or definition. Return the specified JSON.
                """) + $" Reply in {request.Locale}." }
        };
        foreach (var turn in request.History ?? [])
        {
            messages.Add(new { role = "user", content = turn.User });
            messages.Add(new { role = "assistant", content = turn.Assistant });
        }
        messages.Add(new { role = "user", content = request.Text });
        var body = new
        {
            model, stream = false, think = false, format = schema,
            messages,
            options = new { num_ctx = 4096, num_predict = 200, temperature = 0 },
            keep_alive = "5m"
        };
        using var client = new HttpClient(new SocketsHttpHandler
            { UseProxy = false, AllowAutoRedirect = false, UseCookies = false })
            { Timeout = Timeout.InfiniteTimeSpan };
        try
        {
            using var message = new HttpRequestMessage(HttpMethod.Post, new Uri(new Uri(url), "/api/chat"))
                { Content = JsonContent.Create(body) };
            using var response = await client.SendAsync(message, HttpCompletionOption.ResponseHeadersRead, token);
            if (!response.IsSuccessStatusCode || response.Content.Headers.ContentLength > 32768) return fallback;
            await using var stream = await response.Content.ReadAsStreamAsync(token);
            var bytes = new byte[32769];
            var count = await stream.ReadAtLeastAsync(bytes.AsMemory(), bytes.Length, false, token);
            if (count > 32768) return fallback;
            using var envelope = JsonDocument.Parse(bytes.AsMemory(0, count));
            var root = envelope.RootElement;
            if (root.ValueKind != JsonValueKind.Object
                || !root.TryGetProperty("done", out var done) || done.ValueKind != JsonValueKind.True
                || !root.TryGetProperty("message", out var messageValue) || messageValue.ValueKind != JsonValueKind.Object
                || !messageValue.TryGetProperty("content", out var content) || content.ValueKind != JsonValueKind.String)
                return fallback;
            using var payload = JsonDocument.Parse(content.GetString()!);
            var value = payload.RootElement;
            if (paraphrase && value.ValueKind == JsonValueKind.Object && value.EnumerateObject().Count() == 1
                && TryString(value, "meaning", out var paraphrased) && paraphrased.Length is > 0 and <= 240
                && !paraphrased.Any(char.IsControl))
                return new("context", paraphrased.Trim(), "");
            if (value.ValueKind != JsonValueKind.Object || value.EnumerateObject().Count() != 3
                || !TryString(value, "mode", out var mode) || !TryString(value, "meaning", out var meaning)
                || !TryString(value, "quote", out var quote)) return fallback;
            return Validate(request.Text, mode, meaning, quote) ?? fallback;
        }
        catch (Exception exception) when (exception is HttpRequestException or IOException or JsonException)
        {
            return fallback;
        }
    }

    public static Interpretation? Validate(string original, string mode, string meaning, string quote)
    {
        if (meaning.Length > 240 || quote.Length > 80 || meaning.Any(char.IsControl) || quote.Any(char.IsControl))
            return null;
        return mode switch
        {
            "direct" => new(mode, "", ""),
            "context" when !string.IsNullOrWhiteSpace(meaning) => new(mode, meaning.Trim(), ""),
            "clarify" when quote.Length == 0 || original.Contains(quote, StringComparison.Ordinal)
                => new(mode, "", quote),
            _ => null
        };
    }

    private static bool TryString(JsonElement value, string name, out string text)
    {
        text = "";
        if (!value.TryGetProperty(name, out var property) || property.ValueKind != JsonValueKind.String) return false;
        text = property.GetString()!;
        return true;
    }

    public static string Clarification(string locale, string quote) => (locale, quote.Length > 0) switch
    {
        ("uk-UA", true) => $"Що ти маєш на увазі під «{quote}»?",
        ("pl-PL", true) => $"Co masz na myśli przez „{quote}”?",
        ("en-US", true) => $"What do you mean by “{quote}”?",
        ("uk-UA", false) => "Уточни, будь ласка, що саме ти маєш на увазі.",
        ("pl-PL", false) => "Doprecyzuj proszę, co dokładnie masz na myśli.",
        _ => "Could you clarify what you mean?"
    };
}
