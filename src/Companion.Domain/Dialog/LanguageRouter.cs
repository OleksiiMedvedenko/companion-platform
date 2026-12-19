using System.Text.RegularExpressions;

namespace Companion.Domain.Dialog;

public enum LanguageMode { Auto, Ukrainian, Polish, English }
public enum LanguageSource { Explicit, Tutor, Detected, Previous, Default }

public static class DialogLocales
{
    public const string Ukrainian = "uk-UA";
    public const string Polish = "pl-PL";
    public const string English = "en-US";

    public static bool IsSupported(string? locale) => locale is Ukrainian or Polish or English;
}

public sealed record LanguageSelection(string Locale, LanguageSource Source, string? LastReliableLocale);

public sealed partial class LanguageRouter
{
    private static readonly HashSet<string> UkrainianWords = new(StringComparer.Ordinal)
    {
        "привіт", "добрий", "доброго", "день", "ранку", "дякую", "як", "справи", "будь", "ласка",
        "можеш", "розкажи", "сьогодні", "мені", "хочу", "українською", "працюєш", "що", "робиш",
        "щось", "веселе", "смішне", "жарт", "жарти", "поясни", "чому", "зроби", "скажеш",
        "твій", "настрій", "зараз", "допоможи", "потрібно", "треба", "будьласка", "говори", "відповідай",
        "ти", "це", "тебе", "мене", "маєш", "увазі", "розповідай", "підкажи", "допомога"
    };
    private static readonly HashSet<string> PolishWords = new(StringComparer.Ordinal)
    {
        "cześć", "czesc", "dzień", "dzien", "dobry", "dziękuję", "dziekuje", "jak", "się", "sie",
        "masz", "proszę", "prosze", "możesz", "mozesz", "dzisiaj", "chcę", "chce", "polsku", "robisz", "działa", "dziala",
        "powiedz", "opowiedz", "mi", "coś", "cos", "śmiesznego", "smiesznego", "zabawnego", "żart", "zart",
        "dlaczego", "wyjaśnij", "wyjasnij", "pomóż", "pomoz", "dziękuję", "czego", "twoj", "twój", "nastrój"
    };
    private static readonly HashSet<string> EnglishWords = new(StringComparer.Ordinal)
    {
        "hello", "good", "morning", "thank", "thanks", "how", "are", "you", "please", "could",
        "would", "today", "want", "english", "doing", "tell", "what", "working",
        "me", "something", "funny", "joke", "jokes", "story", "explain", "why", "can", "make",
        "say", "about", "write", "help", "your", "my", "this", "that", "please", "give", "some",
        "does", "with", "and", "for", "the", "could", "speak"
    };

    public LanguageSelection Select(string text, LanguageMode mode, string? tutorLocale,
        string? lastReliableLocale, string defaultLocale = DialogLocales.Ukrainian)
    {
        if (!Enum.IsDefined(mode) || (tutorLocale is not null && !DialogLocales.IsSupported(tutorLocale))
            || (lastReliableLocale is not null && !DialogLocales.IsSupported(lastReliableLocale))
            || !DialogLocales.IsSupported(defaultLocale))
        {
            throw new ArgumentException("Unsupported language setting.");
        }

        if (mode != LanguageMode.Auto)
        {
            var locale = mode switch
            {
                LanguageMode.Ukrainian => DialogLocales.Ukrainian,
                LanguageMode.Polish => DialogLocales.Polish,
                _ => DialogLocales.English
            };
            return new(locale, LanguageSource.Explicit, lastReliableLocale);
        }

        if (tutorLocale is not null)
        {
            return new(tutorLocale, LanguageSource.Tutor, lastReliableLocale);
        }

        var detected = Detect(text);
        return detected is not null
            ? new(detected, LanguageSource.Detected, detected)
            : lastReliableLocale is not null
                ? new(lastReliableLocale, LanguageSource.Previous, lastReliableLocale)
                : new(defaultLocale, LanguageSource.Default, null);
    }

    private static string? Detect(string text)
    {
        var words = Words().Matches(text.ToLowerInvariant().Normalize()).Select(match => match.Value)
            .ToHashSet(StringComparer.Ordinal);
        if (words.Count < 2)
        {
            return null;
        }

        var uk = words.Count(UkrainianWords.Contains);
        var pl = words.Count(PolishWords.Contains);
        var en = words.Count(EnglishWords.Contains);
        if (uk >= 2 && pl == 0 && en == 0) return DialogLocales.Ukrainian;
        if (pl >= 2 && uk == 0 && en == 0) return DialogLocales.Polish;
        if (en >= 2 && uk == 0 && pl == 0) return DialogLocales.English;
        return null;
    }

    [GeneratedRegex(@"\p{L}+", RegexOptions.CultureInvariant)]
    private static partial Regex Words();
}
