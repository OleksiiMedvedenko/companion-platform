using System.Diagnostics.CodeAnalysis;
using System.Net.Http.Json;
using System.Text.Json;
using System.Text.Encodings.Web;
using System.Text.RegularExpressions;
using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;
using Companion.Host.Context;

namespace Companion.Host.Providers;

public sealed class OllamaAiProvider(IHttpClientFactory clients, OllamaOptions options,
    IInputNormalizer? context = null, bool? allowAmbiguous = null, CompanionName? companion = null,
    IEncyclopedia? encyclopedia = null) : IAiProvider
{
    private readonly string _name = companion?.Name ?? CompanionName.Default;
    public const string ClientName = "ollama";
    private static readonly JsonSerializerOptions QuotedHistoryJson = new() { Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping };
    private const int MaximumResponseBytes = 32 * 1024;
    private readonly bool _allowAmbiguous = allowAmbiguous ??
        Environment.GetEnvironmentVariable("COMPANION_CONTEXT_AMBIGUOUS") == "1";
    public string Name => "ollama";

    public async Task<AiDialogReply> GenerateAsync(AiDialogRequest request, CancellationToken cancellationToken)
    {
        List<string>? possibleReadings = null;
        var selectedReading = false;
        if (context is not null)
        {
            var resolved = await context.ResolveAsync(request, cancellationToken);
            cancellationToken.ThrowIfCancellationRequested();
            if (resolved.OriginalText == request.Text && resolved.UnknownTerm is { } term)
                return new(request.Locale switch
                {
                    "uk-UA" => $"Не впізнаю «{term}». Де тобі трапилося це слово?",
                    "pl-PL" => $"Nie kojarzę słowa „{term}”. W jakim kontekście się pojawiło?",
                    _ => $"I don’t recognize “{term}”. Where did you come across it?"
                }, request.Locale, Emotion.Neutral);
            if (_allowAmbiguous && request.Locale == "uk-UA" && resolved.OriginalText == request.Text
                && resolved.Alternatives is { Count: > 0 and <= 8 } alternatives)
            {
                foreach (var alternative in alternatives)
                {
                    if (alternative.Text.Length is < 1 or > 600 || alternative.Edits.Count is < 1 or > 2
                        || LocalContextResolver.ApplyEdits(request.Text, alternative.Edits) != alternative.Text)
                        continue;
                    possibleReadings ??= [];
                    if (!possibleReadings.Contains(alternative.Text, StringComparer.Ordinal) && possibleReadings.Count < 6)
                        possibleReadings.Add(alternative.Text);
                }
            }
            if (possibleReadings is null && resolved.OriginalText == request.Text
                && resolved.SuggestedText is { Length: > 0 and <= 600 } suggestion
                && resolved.Edits is { Count: > 0 } edits
                && LocalContextResolver.ApplyEdits(request.Text, edits) == suggestion)
            {
                possibleReadings = [suggestion];
                selectedReading = true;
            }
        }
        AiDialogReply reply;
        IReadOnlyList<string>? notes = null;
        try
        {
            var canLookUp = encyclopedia?.Available == true;
            (reply, var article) = await GenerateOnceAsync(request, false, cancellationToken, false, possibleReadings,
                selectedReading, lookup: canLookUp);
            if (article is not null)
            {
                notes = await encyclopedia!.FindAsync(article, request.Text, cancellationToken);
                (reply, _) = await GenerateOnceAsync(request, false, cancellationToken, false, possibleReadings,
                    selectedReading, thought: false, notes: notes);
            }
        }
        catch (UnusableReplyException)
        {
            // Usually a thought that did not fit. A quick answer is still possible.
            reply = await QuickAsync(false, false);
        }
        // At most two corrections within the original request deadline. A blocked language is never returned.
        for (var correction = 0; ; correction++)
        {
            var wrongLanguage = HasWrongScript(reply.Text, request.Locale);
            var incomplete = LooksIncomplete(reply.Text);
            // One more try for a word of two alphabets. A second one is better than silence.
            if (!wrongLanguage && !incomplete && correction == 0 && MixesAlphabets(reply.Text)) wrongLanguage = true;
            if (!wrongLanguage && !incomplete) return await WithKnownWordsAsync(reply);
            if (correction == (wrongLanguage ? 2 : 1))
                throw new AiProviderException("Local AI returned an incomplete or mismatched reply.");
            var hurt = reply.Hurt;
            reply = await QuickAsync(wrongLanguage, incomplete);
            reply = reply with { Hurt = reply.Hurt || hurt };
        }

        // An invented or foreign word gets one more try. The version with fewer such words is spoken.
        async Task<AiDialogReply> WithKnownWordsAsync(AiDialogReply candidate)
        {
            if (context is not IWordCheck check || request.Locale != DialogLocales.Ukrainian) return candidate;
            var unknown = await UnknownAsync(candidate.Text);
            if (unknown.Length == 0) return candidate;
            try
            {
                var better = (await GenerateOnceAsync(request, false, cancellationToken, false, possibleReadings, selectedReading,
                    thought: false, notes: notes, rewrite: (candidate.Text, unknown))).Reply;
                return !HasWrongScript(better.Text, request.Locale) && !MixesAlphabets(better.Text) && !LooksIncomplete(better.Text)
                    && (await UnknownAsync(better.Text)).Length < unknown.Length
                    ? candidate with { Text = better.Text } : candidate;
            }
            catch (Exception error) when (error is UnusableReplyException or AiProviderException) { return candidate; }

            async Task<string[]> UnknownAsync(string text) => (await check.FindUnknownAsync(text, request.Locale, cancellationToken))
                .Where(word => !request.Text.Contains(word, StringComparison.OrdinalIgnoreCase)).ToArray();
        }

        async Task<AiDialogReply> QuickAsync(bool wrongLanguage, bool incomplete)
        {
            try
            {
                return (await GenerateOnceAsync(request, wrongLanguage, cancellationToken, incomplete,
                    possibleReadings, selectedReading, thought: false, notes: notes)).Reply;
            }
            catch (UnusableReplyException)
            {
                throw new AiProviderException("Invalid local AI dialogue response.");
            }
        }
    }

    // The runtime answered, but not with a complete reply in the agreed shape.
    private sealed class UnusableReplyException : Exception;

    // The oldest turns go in blocks, so the model does not read the whole history again on every turn.
    private static IEnumerable<DialogTurn> FitHistory(IReadOnlyList<DialogTurn> history)
    {
        var skip = 0;
        while (skip < history.Count - 1 && history.Skip(skip).Sum(turn => turn.User.Length + turn.Assistant.Length) > 2400) skip += 2;
        return history.Skip(Math.Min(skip, Math.Max(0, history.Count - 1)));
    }

    private static void AddHistory(List<object> messages, IEnumerable<DialogTurn> history)
    {
        foreach (var turn in history)
        {
            messages.Add(new { role = "user", content = turn.User });
            messages.Add(new { role = "assistant", content = turn.Assistant });
        }
    }

    private async Task<(AiDialogReply Reply, string? Article)> GenerateOnceAsync(AiDialogRequest request, bool correctLanguage,
        CancellationToken cancellationToken, bool correctIncomplete = false,
        IReadOnlyList<string>? possibleReadings = null, bool selectedReading = false, bool thought = true,
        bool lookup = false, IReadOnlyList<string>? notes = null, (string Text, string[] Words)? rewrite = null)
    {
        cancellationToken.ThrowIfCancellationRequested();
        if (!DialogLocales.IsSupported(request.Locale) || !request.Personality.IsValid())
        {
            throw new AiProviderException("Invalid dialogue context.");
        }

        // The order matters: the model writes the thought before the answer.
        var properties = new Dictionary<string, object>();
        if (thought) properties["thought"] = new { type = "string", minLength = 1, maxLength = 900 };
        if (lookup) properties["lookup"] = new { type = "string", maxLength = 80 };
        properties["hurt"] = new { type = "boolean" };
        properties["text"] = new { type = "string", minLength = 1, maxLength = DialogService.MaximumReplyLength };
        properties["emotion"] = new { type = "string", @enum = new[] { "neutral", "happy" } };
        var remembers = request.Memories is not null && rewrite is null;
        if (remembers) properties["memory"] = new { anyOf = new object[] { new { type = "null" }, new
        {
            type = "object", additionalProperties = false, required = new[] { "save", "private", "forget" },
            properties = new
            {
                save = new { anyOf = new object[] { new { type = "null" }, new { type = "string", minLength = 5, maxLength = 120 } } }, @private = new { type = "boolean" },
                forget = new { type = "integer", minimum = 0 }
            }
        } } };
        object Shape(Dictionary<string, object> fields) =>
            new { type = "object", additionalProperties = false, required = fields.Keys.ToArray(), properties = fields };
        var schema = Shape(properties);
        // A reply before the search would be thrown away. With llama.cpp the model stops after the title of the article.
        var shortSearch = thought && lookup && options.LlamaServer;
        if (shortSearch)
        {
            var search = new Dictionary<string, object>
            {
                ["thought"] = properties["thought"], ["lookup"] = new { type = "string", minLength = 2, maxLength = 80 }
            };
            properties["lookup"] = new { type = "string", @enum = new[] { "" } };
            schema = new { anyOf = new[] { Shape(properties), Shape(search) } };
        }
        var messages = new List<object>
        {
            new { role = "system", content = CompanionPrompt.Build(_name, request, thought, lookup, notes) + (possibleReadings is null ? "" :
                selectedReading ? "\nThe current user message has a likely spelling repair. Answer correctedReading directly without discussing spelling; use originalUserText to check that meaning is preserved." :
                "\nThe current user message includes uncertain spelling suggestions. If one clearly matches the user's request, answer it directly without discussing spelling or alternatives. Preserve negation, names and identifiers. Otherwise ask one short question.") + (correctIncomplete ? "\nFinish the answer in one or two complete sentences. End with punctuation." : "") + (correctLanguage
                ? "\nRewrite the entire reply in the requested language. Ukrainian must use Ukrainian vocabulary and grammar, never Russian or Belarusian. Do not transliterate." : "") }
        };
        AddHistory(messages, FitHistory(request.History ?? []));
        var contentText = possibleReadings is null ? request.Text : selectedReading ? JsonSerializer.Serialize(new
            {
                correctedReading = possibleReadings[0],
                originalUserText = request.Text,
                suggestionStatus = "uncalibrated_selected"
            }, QuotedHistoryJson) : JsonSerializer.Serialize(new
            {
                originalUserText = request.Text,
                possibleReadings,
                suggestionStatus = "uncertain"
            }, QuotedHistoryJson);
        messages.Add(new { role = "user", content = contentText });
        if (rewrite is { } draft)
        {
            messages.Add(new { role = "assistant", content = draft.Text });
            messages.Add(new { role = "user", content = $"[Editor, not the user] These words do not exist in Ukrainian: {string.Join(", ", draft.Words)}. "
                + "Return the same reply with ordinary Ukrainian words in their place. Change nothing else." });
        }
        var content = await SendAsync(messages, schema,
            notes is not null ? 0.3 : request.AllowHumor ? 0.7 : 0.4, (thought ? 550 : 256) + (remembers ? 80 : 0), cancellationToken);
        try
        {
            using var payload = JsonDocument.Parse(content);
            var value = payload.RootElement;
            if (shortSearch && value.ValueKind == JsonValueKind.Object && !value.TryGetProperty("text", out _)
                && TryString(value, "lookup", out var search) && search.Trim() is { Length: > 1 and <= 80 } title)
                return (new(title, request.Locale, Emotion.Neutral), title);
            if (value.ValueKind != JsonValueKind.Object || value.EnumerateObject().Any(item => !properties.ContainsKey(item.Name)
                    && !(item.Name == "locale" && item.Value.ValueKind == JsonValueKind.String && item.Value.GetString() == request.Locale))
                || value.EnumerateObject().GroupBy(item => item.Name).Any(group => group.Count() > 1)
                || !TryString(value, "text", out var text) || string.IsNullOrWhiteSpace(text)
                || text.Length > DialogService.MaximumReplyLength
                || !TryString(value, "emotion", out var emotion) || emotion is not ("neutral" or "happy"))
            {
                throw new UnusableReplyException();
            }

            var hurt = value.TryGetProperty("hurt", out var judgement) && judgement.ValueKind == JsonValueKind.True;
            var article = lookup && !hurt && TryString(value, "lookup", out var name) && name.Trim() is { Length: > 1 and <= 80 } wanted
                ? wanted : null;
            return (new(text.Trim(), request.Locale, emotion == "happy" && !hurt ? Emotion.Happy : Emotion.Neutral, hurt,
                remembers ? ReadMemory(value, request.Memories!) : null), article);
        }
        catch (JsonException)
        {
            throw new UnusableReplyException();
        }
    }

    // Only a fact that the model saw can be removed. Anything odd is ignored: the reply matters more.
    private static MemoryChange? ReadMemory(JsonElement value, IReadOnlyList<MemoryFact> known)
    {
        if (!value.TryGetProperty("memory", out var memory) || memory.ValueKind != JsonValueKind.Object) return null;
        var save = TryString(memory, "save", out var text) && !string.IsNullOrWhiteSpace(text) ? text.Trim() : null;
        long? forget = memory.TryGetProperty("forget", out var number) && number.ValueKind == JsonValueKind.Number
            && number.TryGetInt64(out var id) && known.Any(fact => fact.Id == id) ? id : null;
        return save is null && forget is null ? null
            : new(save, !memory.TryGetProperty("private", out var secret) || secret.ValueKind != JsonValueKind.False, forget);
    }

    private async Task<string> SendAsync(List<object> messages, object schema, double temperature,
        int maximumTokens, CancellationToken cancellationToken)
    {
        var address = options.Validate();
        var settings = new Dictionary<string, object>
        {
            ["num_ctx"] = 4096, ["num_predict"] = maximumTokens, ["temperature"] = temperature,
            ["top_p"] = 0.9, ["top_k"] = 40, ["min_p"] = 0.15
        };
        if (options.GpuLayers is { } layers) settings["num_gpu"] = layers;
        var body = new Dictionary<string, object>
        {
            ["model"] = options.Model, ["stream"] = false, ["think"] = false, ["format"] = schema, ["messages"] = messages,
            ["options"] = settings, ["keep_alive"] = "30m"
        };

        if (options.LlamaServer)
            body = new()
            {
                ["messages"] = messages, ["stream"] = false, ["max_tokens"] = maximumTokens, ["temperature"] = temperature,
                ["top_p"] = 0.9, ["top_k"] = 40, ["min_p"] = 0.15, ["cache_prompt"] = true,
                ["response_format"] = new { type = "json_schema", json_schema = new { name = "reply", schema } }
            };

        try
        {
            using var client = clients.CreateClient(ClientName);
            using var message = new HttpRequestMessage(HttpMethod.Post, new Uri(address, options.LlamaServer ? "/v1/chat/completions" : "/api/chat"))
            {
                Content = JsonContent.Create(body)
            };
            if (options.LlamaServer && options.ApiKey is { Length: > 0 } key) message.Headers.Authorization = new("Bearer", key);
            using var response = await client.SendAsync(message, HttpCompletionOption.ResponseHeadersRead, cancellationToken);
            if (!response.IsSuccessStatusCode || response.Content.Headers.ContentLength > MaximumResponseBytes)
            {
                throw new AiProviderException("Local AI request failed.");
            }

            await using var stream = await response.Content.ReadAsStreamAsync(cancellationToken);
            var bytes = new byte[MaximumResponseBytes + 1];
            var count = await stream.ReadAtLeastAsync(bytes.AsMemory(), bytes.Length, false, cancellationToken);
            if (count > MaximumResponseBytes)
            {
                throw new AiProviderException("Local AI response exceeds the limit.");
            }

            using var envelope = JsonDocument.Parse(bytes.AsMemory(0, count));
            var root = envelope.RootElement;
            if (options.LlamaServer)
            {
                if (root.ValueKind != JsonValueKind.Object || !root.TryGetProperty("choices", out var choices)
                    || choices.ValueKind != JsonValueKind.Array || choices.GetArrayLength() != 1) throw new UnusableReplyException();
                root = choices[0];
            }
            else if (root.ValueKind != JsonValueKind.Object || !root.TryGetProperty("done", out var done)
                || done.ValueKind != JsonValueKind.True) throw new UnusableReplyException();
            if (root.ValueKind != JsonValueKind.Object || !root.TryGetProperty("message", out var reply)
                || reply.ValueKind != JsonValueKind.Object || !TryString(reply, "role", out var role)
                || role != "assistant" || !TryString(reply, "content", out var content)
                || (root.TryGetProperty(options.LlamaServer ? "finish_reason" : "done_reason", out var reason)
                    && (reason.ValueKind != JsonValueKind.String || reason.GetString() != "stop"))
                || (reply.TryGetProperty("tool_calls", out var tools)
                    && tools.ValueKind != JsonValueKind.Null
                    && (tools.ValueKind != JsonValueKind.Array || tools.GetArrayLength() != 0)))
            {
                throw new UnusableReplyException();
            }

            cancellationToken.ThrowIfCancellationRequested();
            return content;
        }
        catch (Exception exception) when (exception is HttpRequestException or IOException or JsonException)
        {
            cancellationToken.ThrowIfCancellationRequested();
            throw new AiProviderException("Local AI unavailable or invalid response.");
        }
    }

    private static bool LooksIncomplete(string text)
    {
        var trimmed = text.TrimEnd();
        return trimmed.Length >= 30 && !".!?…»”`)]}".Contains(trimmed[^1]);
    }

    // Owner rule: no Russian or Belarusian in any reply. One such letter or word is enough. None of these exist in Ukrainian.
    private static readonly char[] BlockedLetters = ['ы', 'э', 'ё', 'ъ', 'ў'];
    private static readonly HashSet<string> BlockedWords = new(StringComparer.Ordinal)
    {
        "и", "что", "чтобы", "как", "его", "или", "если", "есть", "нет", "только", "когда", "где", "очень", "она", "они",
        "оно", "сейчас", "потому", "почему", "который", "которая", "которое", "которые", "это", "этот", "меня", "тебя",
        "можно", "нужно", "хорошо", "привет", "спасибо", "могу", "еще", "конечно", "всегда", "человек", "сегодня", "ничего", "здесь", "больше", "после", "хочешь", "интересно", "зовут", "расскажу", "считают", "имеют", "может", "понимаю",
        "падать", "падает", "дождь", "капли", "облаках", "воздуха", "тяжелыми", "удерживал", "формируя", "собственной",
        "што", "гэта", "гэты", "дзе", "калі", "няма", "вельмі", "толькі", "яшчэ", "цяпер", "чаму", "мяне", "цябе",
        "прывітанне", "дзякуй", "ёсць", "сэрца", "вучоныя", "лічаць", "маюць", "якія", "якая", "можа", "магу", "дапамагчы"
    };

    // "ліiteral" or "моїCircuits". A capital abbreviation with a Ukrainian ending is fine, for example "PDFу".
    private static bool MixesAlphabets(string text) => Regex.IsMatch(text,
        @"\p{IsCyrillic}[A-Za-z]|[a-z]\p{IsCyrillic}", RegexOptions.CultureInvariant);

    private static bool HasWrongScript(string text, string locale)
    {
        // Code examples can legitimately use a different writing system.
        var prose = Regex.Replace(text, @"```[\s\S]*?```|`[^`]*`", " ", RegexOptions.CultureInvariant);
        var cyrillic = prose.Count(c => c is >= '\u0400' and <= '\u052f');
        var latin = prose.Count(c => c is >= 'A' and <= 'Z' or >= 'a' and <= 'z' or >= '\u00c0' and <= '\u024f');
        var words = Regex.Matches(prose, @"\p{L}+", RegexOptions.CultureInvariant).Count;
        if (cyrillic > 0 && Regex.Matches(prose.ToLowerInvariant(), @"\p{L}+")
            .Any(match => BlockedWords.Contains(match.Value) || match.Value.IndexOfAny(BlockedLetters) >= 0)) return true;
        if (prose.Any(c => char.IsLetter(c) && c is not (>= '\u0400' and <= '\u052f') and not (>= 'A' and <= 'z') and not (>= '\u00c0' and <= '\u024f')
            and not ('\u00aa' or '\u00b5' or '\u00ba'))) return true;
        if (words < 3) return false;
        return locale == DialogLocales.Ukrainian
            ? cyrillic == 0 && latin >= 12
            : cyrillic >= 12 && latin == 0;
    }

    private static bool TryString(JsonElement value, string name, [NotNullWhen(true)] out string? text)
    {
        text = null;
        if (!value.TryGetProperty(name, out var property) || property.ValueKind != JsonValueKind.String)
        {
            return false;
        }
        text = property.GetString();
        return text is not null;
    }
}
