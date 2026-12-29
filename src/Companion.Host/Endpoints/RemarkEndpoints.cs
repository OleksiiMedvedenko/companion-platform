using Companion.Application.Dialog;
using Companion.Application.Simulation;
using Companion.Domain.Dialog;

namespace Companion.Host.Endpoints;

public sealed record RemarkRequest(string? Locale, string? Feeling, string[]? Said);

// One short grumble after too much petting. No answer means that Studio takes a fixed line.
public static class RemarkEndpoints
{
    public const int MaximumLength = 110;
    private static readonly TimeSpan Limit = TimeSpan.FromSeconds(12);

    public static void MapRemarkEndpoints(this WebApplication app) => app.MapPost("/api/remark", async (RemarkRequest request,
        IAiProvider provider, PersonalityProfile personality, SimulationService simulation, HttpContext context, CancellationToken token) =>
    {
        context.Response.Headers.CacheControl = "no-store";
        if (!IsValid(request)) return Results.BadRequest();
        if (provider.Name == "fake" || !simulation.GetDialogPermission().Allowed) return Results.NoContent();
        return await WriteAsync(provider, personality, request, token) is { } text
            ? Results.Ok(new { text }) : Results.NoContent();
    });

    public static bool IsValid(RemarkRequest request) => request.Locale is { } locale && DialogLocales.IsSupported(locale) &&
        request.Feeling is "annoyed" or "offended" &&
        (request.Said is null || (request.Said.Length <= 6 && request.Said.All(line => line is { Length: > 0 and <= MaximumLength })));

    public static async Task<string?> WriteAsync(IAiProvider provider, PersonalityProfile personality,
        RemarkRequest request, CancellationToken token)
    {
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(token);
        timeout.CancelAfter(Limit);
        try
        {
            var reply = await provider.GenerateAsync(new(Instruction(request), request.Locale!, personality, true), timeout.Token);
            return Accept(reply.Text, request.Said);
        }
        catch (AiProviderException) { return null; }
        catch (OperationCanceledException) when (!token.IsCancellationRequested) { return null; }
    }

    // One line that can be spoken, and not one of the last ones.
    public static string? Accept(string? text, IReadOnlyCollection<string>? said)
    {
        var line = text?.Trim().Trim('"', '«', '»', '„', '”', '“').Trim();
        return line is { Length: >= 5 and <= MaximumLength } && !line.Contains('\n') && !line.Any(c => c is '*' or '#' or '{' or '<') &&
            line.EnumerateRunes().All(rune => rune.Value < 0x2600) &&
            said?.Contains(line, StringComparer.OrdinalIgnoreCase) != true ? line : null;
    }

    // The local model mixes up who is petted without the plain roles, and finds the tone only from examples.
    private static readonly Dictionary<string, (string Language, string[] Annoyed, string[] Offended)> Tone = new()
    {
        [DialogLocales.Ukrainian] = ("Ukrainian",
            ["Я не лампа, бажань не виконую.", "Ще трохи, і протреш мене до дірки.", "Далі погладжування за тарифом.", "Ніжність прийнято. Черга переповнена."],
            ["Усе, мене немає вдома.", "Розмовляй поки що з чайником.", "Перерва. Мій антистрес скінчився."]),
        [DialogLocales.Polish] = ("Polish",
            ["Nie jestem lampą, życzeń nie spełniam.", "Jeszcze trochę i przetrzesz mnie na wylot.", "Dalsze głaskanie według cennika.", "Czułość przyjęta. Kolejka pełna."],
            ["Koniec, nie ma mnie w domu.", "Porozmawiaj na razie z czajnikiem.", "Przerwa. Mój antystres się skończył."]),
        [DialogLocales.English] = ("English",
            ["I am not a lamp, I grant no wishes.", "A bit more and you will rub a hole in me.", "Further petting is billed by the minute.", "Affection received. The queue is full."],
            ["That is it, I am not at home.", "Go and talk to the kettle for now.", "Break time. My patience has run out."])
    };
    private static readonly string[] Topics = ["a museum exhibit", "a cat", "a doorbell", "a queue in an office", "working hours", "a warranty", "polish and shine",
        "a price list", "a software update", "a stress ball", "a battery", "a complaint form", "a lucky statue", "a button that does nothing"];

    private static string Instruction(RemarkRequest request)
    {
        var (language, annoyed, offended) = Tone[request.Locale!];
        var examples = request.Feeling == "offended" ? offended : annoyed;
        return $"""
            Scene: you are a small desk robot. A human strokes YOUR head with a hand, again and again. You have had enough{(request.Feeling == "offended" ? " and you turned away, playfully offended" : "")}.
            Say one deadpan sarcastic line to the human, in first person, about your own head or your patience. It must make literal sense and be easy to get.
            Style examples: {string.Join(" / ", examples)}
            Write a new line in natural {language}, 3 to 9 words, a joke about {Topics[Random.Shared.Next(Topics.Length)]}. No question, no offer of help, no gendered words about yourself.
            {(request.Said is { Length: > 0 } said ? "Already said, do not repeat: " + string.Join(" / ", said) : "")}
            """;
    }
}
