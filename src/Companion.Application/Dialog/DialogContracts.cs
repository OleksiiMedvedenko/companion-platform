using Companion.Domain.Behavior;
using Companion.Domain.Dialog;

namespace Companion.Application.Dialog;

public sealed record DialogInput(Guid CorrelationId, string Text, LanguageMode Mode,
    string? TutorLocale, string? LastReliableLocale, bool AllowHumor, IReadOnlyList<DialogTurn>? History = null);

public sealed record DialogTurn(string User, string Assistant);

public sealed record AiDialogRequest(string Text, string Locale, PersonalityProfile Personality, bool AllowHumor,
    IReadOnlyList<DialogTurn>? History = null, int Mood = 50, IReadOnlyList<MemoryFact>? Memories = null);

public sealed record AiDialogReply(string Text, string Locale, Emotion Emotion, bool Hurt = false, MemoryChange? Memory = null);

public interface IAiProvider
{
    string Name { get; }
    Task<AiDialogReply> GenerateAsync(AiDialogRequest request, CancellationToken cancellationToken);
}

public sealed class AiProviderException(string message) : Exception(message) { }

public enum DialogOutcome { Completed, Fallback, Suppressed, Busy }

public sealed record DialogResult(Guid CorrelationId, DialogOutcome Outcome, string Provider,
    LanguageSelection Language, string? Text, Emotion? Emotion)
{
    public int V => 1;
    public string PrivacyMode => "guest";
}
