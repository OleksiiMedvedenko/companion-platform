using System.Diagnostics;
using System.Net.Http.Json;
using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Host.Context;
using Companion.Host.Providers;

if (args.Length == 1 && args[0] == "--self-test")
{
    var checks = new (string Original, string Proposed, string Reason)[]
    {
        ("Привіт", "Привіт", "unchanged"),
        ("цікавге", "цікаве", "accepted"),
        ("помилкка", "помилка", "accepted"),
        ("userNmae", "userName", "rejected-identifier"),
        ("API", "Api", "rejected-identifier"),
        ("port_12", "port_13", "rejected-identifier"),
        ("Muni", "Money", "rejected-identifier"),
        ("Що нового?", "Що нового!", "rejected-structure"),
        ("в збір ці", "в збірці", "rejected-structure"),
        ("збірка", "підручник", "rejected-distance")
    };
    foreach (var check in checks)
        if (TranscriptRepair.Validate(check.Original, check.Proposed).Reason != check.Reason)
            throw new InvalidOperationException($"Failed: {check.Original}");
    Console.WriteLine($"{checks.Length} repair guard checks passed.");
    return 0;
}

if (args.Length is < 4 or > 5 || args[3] is not ("baseline" or "repair" or "intent" or "paraphrase" or "plan" or "plan-think" or "lexical" or "normalized"))
{
    Console.Error.WriteLine("Usage: DialogueEvaluation <loopback-url> <model> <cases.json> <baseline|repair|intent|paraphrase|plan|plan-think|lexical|normalized> [case-id,...]");
    return 2;
}

var options = new OllamaOptions { BaseUrl = args[0], Model = args[1],
    GpuLayers = int.TryParse(Environment.GetEnvironmentVariable("COMPANION_EVAL_GPU_LAYERS"), out var layers) ? layers : null,
    LlamaServer = Environment.GetEnvironmentVariable("COMPANION_EVAL_LLAMA") == "1", ApiKey = Environment.GetEnvironmentVariable("LLAMA_API_KEY") };
options.Validate();
var json = new JsonSerializerOptions { PropertyNameCaseInsensitive = true };
var cases = JsonSerializer.Deserialize<EvaluationCase[]>(await File.ReadAllTextAsync(args[2]), json)
    ?? throw new InvalidDataException("Missing cases.");
var factory = new EvaluationFactory(args[3]);
// COMPANION_WIKI_DATA turns the offline Wikipedia on, as in the Host.
using var encyclopedia = new LocalEncyclopedia(Microsoft.Extensions.Logging.Abstractions.NullLogger<LocalEncyclopedia>.Instance);
// COMPANION_CONTEXT_DATA turns the spelling worker on, as in the Host.
using var words = Environment.GetEnvironmentVariable("COMPANION_CONTEXT_DATA") is { Length: > 0 }
    ? new LocalContextResolver(Microsoft.Extensions.Logging.Abstractions.NullLogger<LocalContextResolver>.Instance) : null;
if (words is not null)
{
    await words.StartAsync(default);
    for (var i = 0; i < 90 && (await words.FindUnknownAsync("бурмотронка", "uk-UA", default)).Count == 0; i++) await Task.Delay(1000);
}
var provider = new OllamaAiProvider(factory, options, words, encyclopedia: encyclopedia);
// COMPANION_EVAL_MEMORY=1 answers with memory on and a few invented facts, as in the Host.
MemoryFact[]? memories = Environment.GetEnvironmentVariable("COMPANION_EVAL_MEMORY") == "1" ? [
    new(1, "Любить каву без цукру.", "", DateTimeOffset.UtcNow.AddDays(-3), false),
    new(2, "Має кішку Мурку, їй три роки.", "", DateTimeOffset.UtcNow.AddDays(-3), false),
    new(3, "Працює вчителем фізики.", "", DateTimeOffset.UtcNow.AddDays(-20), false)] : null;
JsonObject? lexicalHints = null;
JsonObject? normalizedCases = null;
if (args[3] == "lexical")
{
    var path = Environment.GetEnvironmentVariable("COMPANION_EVAL_HINTS")
        ?? throw new InvalidOperationException("Set COMPANION_EVAL_HINTS to the generated hints file.");
    lexicalHints = JsonNode.Parse(await File.ReadAllTextAsync(path))?.AsObject()
        ?? throw new InvalidDataException("Invalid hints file.");
}
if (args[3] == "normalized")
{
    var path = Environment.GetEnvironmentVariable("COMPANION_EVAL_NORMALIZED")
        ?? throw new InvalidOperationException("Set COMPANION_EVAL_NORMALIZED to the generated file.");
    normalizedCases = JsonNode.Parse(await File.ReadAllTextAsync(path))?.AsObject()
        ?? throw new InvalidDataException("Invalid normalized file.");
}
if (args.Length == 5)
{
    var ids = args[4].Split(',', StringSplitOptions.RemoveEmptyEntries).ToHashSet(StringComparer.Ordinal);
    if (ids.Count == 0 || ids.Except(cases.Select(item => item.Id)).Any())
        throw new ArgumentException("Unknown case ID.");
    cases = cases.Where(item => ids.Contains(item.Id)).ToArray();
}
var sessions = new Dictionary<string, List<DialogTurn>>(StringComparer.Ordinal);
var failures = 0;
var consecutiveFailures = 0;
foreach (var item in cases)
{
    using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(args[3] == "plan-think" ? 60 : 30));
    var watch = Stopwatch.StartNew();
    try
    {
        var history = item.Session is not null && sessions.TryGetValue(item.Session, out var previous)
            ? previous.ToArray() : item.History;
        var request = new AiDialogRequest(item.Text, item.Locale, new(), item.Humor, history, item.Mood, memories);
        var repair = new RepairResult(item.Text, "disabled");
        if (normalizedCases?[item.Id] is JsonObject normalized)
        {
            var candidate = normalized["text"]?.GetValue<string>();
            if (candidate is null || candidate.Length is < 1 or > 600)
                throw new InvalidDataException("Invalid normalized text.");
            repair = new(candidate, candidate == item.Text ? "unchanged" : "ranked");
            request = request with { Text = candidate };
        }
        double repairSeconds = 0;
        var interpretation = new Interpretation("direct", "", "");
        double intentSeconds = 0;
        factory.Hint = null;
        factory.Plan = null;
        if (lexicalHints?[item.Id] is JsonArray suggestions && suggestions.Count > 0)
            factory.Hint = suggestions.ToJsonString(new JsonSerializerOptions
                { Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping });
        if (args[3] is "intent" or "paraphrase")
        {
            using var intentTimeout = CancellationTokenSource.CreateLinkedTokenSource(timeout.Token);
            intentTimeout.CancelAfter(TimeSpan.FromSeconds(15));
            var intentWatch = Stopwatch.StartNew();
            try
            {
                interpretation = await ContextInterpreter.InterpretAsync(args[0], args[1], request, intentTimeout.Token,
                    args[3] == "paraphrase");
            }
            catch (OperationCanceledException) when (!timeout.IsCancellationRequested)
            {
                interpretation = new("direct", "", "");
            }
            intentSeconds = Math.Round(intentWatch.Elapsed.TotalSeconds, 2);
            if (interpretation.Mode == "context") factory.Hint = interpretation.Meaning;
        }
        if (args[3] == "repair")
        {
            using var repairTimeout = new CancellationTokenSource(TimeSpan.FromSeconds(15));
            var repairWatch = Stopwatch.StartNew();
            try
            {
                repair = await TranscriptRepair.ProposeAsync(args[0], args[1], request, repairTimeout.Token);
            }
            catch (OperationCanceledException) when (repairTimeout.IsCancellationRequested)
            {
                repair = new(item.Text, "timeout");
            }
            repairSeconds = Math.Round(repairWatch.Elapsed.TotalSeconds, 2);
            request = request with { Text = repair.Text };
        }
        var reply = interpretation.Mode == "clarify"
            ? new AiDialogReply(ContextInterpreter.Clarification(item.Locale, interpretation.Quote), item.Locale, Emotion.Neutral)
            : await provider.GenerateAsync(request, timeout.Token);
        consecutiveFailures = 0;
        if (item.Session is not null)
        {
            if (!sessions.TryGetValue(item.Session, out var turns)) sessions[item.Session] = turns = [];
            turns.Add(new DialogTurn(item.Text, reply.Text));
            if (turns.Count > 3) turns.RemoveAt(0);
        }
        Console.WriteLine(JsonSerializer.Serialize(new
        {
            item.Id, variant = args[3], item.Expect, passed = item.Passed(reply.Text), seconds = Math.Round(watch.Elapsed.TotalSeconds, 2),
            reply = reply.Text, hurt = reply.Hurt, emotion = reply.Emotion.ToString(),
            original = item.Text, normalized = repair.Text, repair = repair.Reason, repairSeconds,
            interpretation, intentSeconds, plan = factory.Plan
        }));
    }
    catch (Exception exception) when (exception is AiProviderException or OperationCanceledException)
    {
        failures++;
        consecutiveFailures++;
        Console.WriteLine(JsonSerializer.Serialize(new { item.Id, variant = args[3], seconds = Math.Round(watch.Elapsed.TotalSeconds, 2), error = exception.GetType().Name, reason = exception.Message }));
        if (consecutiveFailures >= 3) break;
    }
}
return failures == 0 ? 0 : 1;

sealed record EvaluationCase(string Id, string Locale, string Text, bool Humor, string Expect,
    int Mood = 50, DialogTurn[]? History = null, string? Session = null, string? Must = null, string? MustNot = null)
{
    // Only for answers that a pattern can check. Humor and style still need a reader.
    public bool? Passed(string reply) => Must is null && MustNot is null ? null
        : (Must is null || Regex.IsMatch(reply, Must)) && (MustNot is null || !Regex.IsMatch(reply, MustNot));
}

sealed class EvaluationFactory(string variant) : IHttpClientFactory
{
    public string? Hint { get; set; }
    public string? Plan { get; set; }
    public HttpClient CreateClient(string name) => new(new PromptHandler(variant, Hint, value => Plan = value))
        { Timeout = Timeout.InfiniteTimeSpan };
}

sealed class PromptHandler(string variant, string? hint, Action<string> capturePlan) : DelegatingHandler(new SocketsHttpHandler
    { UseProxy = false, AllowAutoRedirect = false, UseCookies = false })
{
    protected override async Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken token)
    {
        if (hint is not null && request.Content is not null)
        {
            var body = JsonNode.Parse(await request.Content.ReadAsStringAsync(token))!;
            var messages = body["messages"]!.AsArray();
            var system = messages[0]!["content"]!.GetValue<string>();
            messages[0]!["content"] = system + (variant == "lexical"
                ? "\nThe final user message includes possible spelling variants. Treat them as suggestions only. Use conversation context to choose a fitting meaning and preserve exact identifiers."
                : "\nThe final user message contains the original message and a tentative interpretation. Use the original as authoritative and the interpretation only when it fits.");
            var original = messages[^1]!["content"]!.GetValue<string>();
            var userData = variant == "lexical"
                ? JsonSerializer.Serialize(new { message = original, possibleSpelling = JsonNode.Parse(hint) },
                    new JsonSerializerOptions { Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping })
                : JsonSerializer.Serialize(new { message = original, possibleMeaning = hint },
                    new JsonSerializerOptions { Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping });
            messages[^1]!["content"] = userData;
            request.Content = new StringContent(body.ToJsonString(), Encoding.UTF8, "application/json");
        }
        if (variant is "plan" or "plan-think" && request.Content is not null)
        {
            var body = JsonNode.Parse(await request.Content.ReadAsStringAsync(token))!;
            var schema = body["format"]!;
            var properties = new JsonObject
            {
                ["intent"] = new JsonObject { ["type"] = "string", ["minLength"] = 1, ["maxLength"] = 240 }
            };
            foreach (var property in schema["properties"]!.AsObject())
                properties[property.Key] = property.Value?.DeepClone();
            schema["properties"] = properties;
            schema["required"]!.AsArray().Insert(0, JsonValue.Create("intent"));
            body["messages"]![0]!["content"] = body["messages"]![0]!["content"]!.GetValue<string>() +
                "\nFirst write a brief statement of the user's intended request in intent. Use context for likely typos, preserve exact names and code, and acknowledge unresolved ambiguity. Then answer in text.";
            body["think"] = variant == "plan-think";
            body["options"]!["num_predict"] = variant == "plan-think" ? 1024 : 384;
            request.Content = new StringContent(body.ToJsonString(), Encoding.UTF8, "application/json");
        }
        var response = await base.SendAsync(request, token);
        if (variant is "plan" or "plan-think" && response.IsSuccessStatusCode
            && response.Content.Headers.ContentLength is null or <= 32768)
        {
            var raw = await response.Content.ReadAsStringAsync(token);
            try
            {
                var envelope = JsonNode.Parse(raw);
                var content = envelope?["message"]?["content"]?.GetValue<string>();
                if (content is not null && JsonNode.Parse(content) is JsonObject payload
                    && payload["intent"] is JsonValue intent)
                {
                    capturePlan(intent.GetValue<string>());
                    payload.Remove("intent");
                    envelope!["message"]!["content"] = payload.ToJsonString();
                    raw = envelope.ToJsonString();
                }
            }
            catch (JsonException) { }
            response.Content.Dispose();
            response.Content = new StringContent(raw, Encoding.UTF8, "application/json");
        }
        return response;
    }
}
