namespace Companion.Host.Voice;

public sealed class LocalSpeechVoice(LocalPiperVoice piper, LocalHolosVoice holos)
{
    public string[] Locales => Voices.Select(voice => voice.Locale).ToArray();

    public PiperVoiceInfo[] Voices
    {
        get
        {
            var voices = piper.Voices.Where(voice => !holos.Available || voice.Locale != "uk-UA").ToList();
            if (holos.Available) voices.Insert(0, new PiperVoiceInfo("uk-UA", "Speaker_84", "HolosTTS"));
            return voices.ToArray();
        }
    }

    public Task<byte[]?> SynthesizeAsync(string locale, string text, CancellationToken cancellationToken) =>
        locale == "uk-UA" && holos.Available
            ? holos.SynthesizeAsync(text, cancellationToken)
            : piper.SynthesizeAsync(locale, text, cancellationToken);
}
