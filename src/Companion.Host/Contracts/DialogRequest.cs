using System.Text.Json.Serialization;
using Companion.Application.Dialog;
using Companion.Domain.Dialog;

namespace Companion.Host.Contracts;

public sealed record DialogRequest
{
    [JsonPropertyName("v")]
    public int Version { get; init; }
    public Guid? CorrelationId { get; init; }
    public string? Text { get; init; }
    public LanguageMode Mode { get; init; } = LanguageMode.Auto;
    public string? TutorLocale { get; init; }
    public string? LastReliableLocale { get; init; }
    public bool AllowHumor { get; init; } = true;
    public DialogTurn[]? History { get; init; }
}

public static class DialogRequestValidator
{
    public const int MaximumTurns = 8;
    public const int MaximumBodySize = 32 * 1024;

    public static bool TryNormalize(DialogRequest request, out DialogInput? input,
        out Dictionary<string, string[]> errors)
    {
        input = null;
        errors = new(StringComparer.Ordinal);
        if (request.Version != 1) errors["v"] = ["Only protocol version 1 is supported."];
        if (request.CorrelationId is null || request.CorrelationId == Guid.Empty)
            errors["correlationId"] = ["A non-empty correlation UUID is required."];
        if (string.IsNullOrWhiteSpace(request.Text) || request.Text.Length > DialogService.MaximumInputLength)
            errors["text"] = ["Text must contain 1-600 UTF-16 code units and must not be blank."];
        if (!Enum.IsDefined(request.Mode)) errors["mode"] = ["Unsupported language mode."];
        if (request.TutorLocale is not null && !DialogLocales.IsSupported(request.TutorLocale))
            errors["tutorLocale"] = ["Unsupported tutor locale."];
        if (request.LastReliableLocale is not null && !DialogLocales.IsSupported(request.LastReliableLocale))
            errors["lastReliableLocale"] = ["Unsupported previous locale."];
        if (request.History is { } history && (history.Length > MaximumTurns || history.Any(turn => turn is null ||
            string.IsNullOrWhiteSpace(turn.User) || turn.User.Length > 400 ||
            string.IsNullOrWhiteSpace(turn.Assistant) || turn.Assistant.Length > 400)))
            errors["history"] = ["History must contain at most eight bounded, nonempty turns."];
        if (errors.Count != 0) return false;

        input = new(request.CorrelationId.GetValueOrDefault(), request.Text!, request.Mode,
            request.TutorLocale, request.LastReliableLocale, request.AllowHumor, request.History);
        return true;
    }
}
