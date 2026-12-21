using System.Text.RegularExpressions;
using Companion.Application.Dialog;

namespace Companion.Host.Providers;

// Source notes and scope are documented in docs/LOCAL-FACTS.md.
internal static class LocalFactNotes
{
    private sealed record Note(string Topic, string Subject, string Anchor, string Evidence);

    private static readonly Note[] Notes =
    [
        new("space", @"венер\w*|wenus|venus", @"оберт\w*|обертання|obr[oó]t\w*|rotat\w*|243",
            "Venus takes about 243 Earth days to spin once relative to the stars, but only 225 to orbit the Sun. One rotation takes longer than its year. Rotation is different from sunrise to sunrise."),
        new("space", @"місяц\w*|місяць|księżyc\w*|moon", @"сторон\w*|бік|боком|stron\w*|side|face|оберт\w*|rotat\w*",
            "We mostly see the same side of the Moon because it rotates once on its axis per orbit around Earth. Its far side also gets sunlight."),
        new("space", @"сатурн\w*|saturn\w*", @"кільц\w*|кілець|pierścien\w*|rings?",
            "Saturn's rings consist of individual orbiting pieces of ice and rock. Their sizes vary from dust grains to much larger chunks."),
        new("space", @"комет\w*|komet\w*|comets?", @"хвост\w*|хвіст|ogon\w*|tails?",
            "Comets can have two tails, one of dust and one of ions. Solar radiation pushes on dust and the solar wind sweeps ions away from the Sun."),
        new("nature", @"земл\w*|ziemi\w*|earth", @"сезон\w*|пори|пір|seasons?|pory",
            "Seasons result from Earth's axial tilt. While one hemisphere gets more direct sunlight in summer, the other has winter."),
        new("nature", @"океан\w*|ocean\w*", @"син\w*|блакит\w*|колір|niebies\w*|blue",
            "Water absorbs red light more strongly than blue. That helps explain the blue color of deep clear ocean water. Other materials can change the color."),
        new("nature", @"неб[оаі]|nieb[oa]|sky", @"син\w*|блакит\w*|колір|niebies\w*|blue",
            "In daylight air molecules scatter shorter blue wavelengths more strongly than red. Scattered blue light reaches us from all over the sky.")
    ];

    private const string Vacuum = "NASA describes exposure to vacuum as very dangerous. It does not cause the body or eyes to explode. Lack of oxygen can rapidly cause unconsciousness. Correct the myth directly without extra mechanisms, time estimates or medical advice.";

    private static bool Has(string text, string pattern) => Regex.IsMatch(text, @"\b(?:" + pattern + @")\b",
        RegexOptions.IgnoreCase | RegexOptions.CultureInvariant, TimeSpan.FromMilliseconds(100));

    public static string? Select(AiDialogRequest request, bool reassess, int sample)
    {
        var previous = request.History?.LastOrDefault();
        var text = reassess && previous is not null ? previous.Assistant : request.Text;
        if (text.Contains('\u0060') ||
            Has(text, @"жарт\w*|сміш\w*|вигад\w*|анекдот\w*|jokes?|funny|fiction|żart\w*|śmiesz\w*"))
            return null;
        if (Has(text, @"вакуум\w*|місяц\w*|moon|vacuum|próżni\w*|księżyc\w*") &&
            Has(text, @"очі|очей|око|тіло|eyes?|body|oczy|ciało") &&
            Has(text, @"тиск\w*|pressure|ciśnieni\w*|вибух\w*|розірв\w*|explod\w*|burst|pęk\w*|wybuch\w*"))
            return Vacuum;

        var exact = Notes.Where(note => Has(text, note.Subject) && Has(text, note.Anchor)).ToArray();
        if (exact.Length == 1) return exact[0].Evidence;
        if (reassess || text.Length > 120 ||
            !Has(text, @"цікав\w*|факт\w*|interesting|facts?|cieka\w*|fakt\w*"))
            return null;

        var target = Regex.Match(text, @"\b(?:про|about|o)\s+(?:the\s+)?(\p{L}+)[.!? ]*$",
            RegexOptions.IgnoreCase | RegexOptions.CultureInvariant, TimeSpan.FromMilliseconds(100));
        if (!target.Success) return null;
        var subject = target.Groups[1].Value;
        var specific = Notes.FirstOrDefault(note => Has(subject, note.Subject));
        if (specific is not null) return specific.Evidence;
        var topic = Has(subject, @"космос\w*|астрономі\w*|всесвіт\w*|space|astronomy|universe|kosmos\w*") ? "space"
            : Has(subject, @"природ\w*|nature|przyrod\w*") ? "nature" : null;
        if (topic is null) return null;
        var available = Notes.Where(note => note.Topic == topic &&
            !(request.History ?? []).Any(turn => Has(turn.Assistant, note.Subject))).ToArray();
        return available.Length == 0 ? null : available[sample % available.Length].Evidence;
    }
}
