using Companion.Domain.Behavior;

namespace Companion.Application.Dialog;

// A reply that begins with a plain yes or no. "Nie śpię" and "No matter" are sentences, not answers,
// so punctuation or the end has to follow.
public static class DialogGesturePolicy
{
    // True for yes, false for no, null for everything else.
    public static bool? Select(DialogResult result)
    {
        if (result is not { Outcome: DialogOutcome.Completed, Text: { } text }) return null;
        if (result.Emotion is Emotion.Angry or Emotion.Offended or Emotion.Crying) return null; // the face says it
        var words = result.Language.Locale switch
        {
            "uk-UA" => (Yes: "так", No: "ні"),
            "pl-PL" => (Yes: "tak", No: "nie"),
            "en-US" => (Yes: "yes", No: "no"),
            _ => default
        };
        text = text.TrimStart();
        return Begins(text, words.Yes) ? true : Begins(text, words.No) ? false : null;
    }

    private static bool Begins(string text, string? word) => word is not null &&
        text.StartsWith(word, StringComparison.OrdinalIgnoreCase) &&
        (text.Length == word.Length || text[word.Length] is ',' or '.' or '!' or '…' or ':' or ';' ||
            text[word.Length..].TrimStart() is ['—' or '–' or '-', ..]);
}
