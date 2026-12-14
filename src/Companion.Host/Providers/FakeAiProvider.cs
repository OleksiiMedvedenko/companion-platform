using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;

namespace Companion.Host.Providers;

public sealed class FakeAiProvider : IAiProvider
{
    public string Name => "fake";

    public Task<AiDialogReply> GenerateAsync(AiDialogRequest request, CancellationToken cancellationToken)
    {
        cancellationToken.ThrowIfCancellationRequested();
        var playful = request.AllowHumor && request.Personality.Humor >= 60
            && request.Personality.Playfulness >= 60;
        var text = (request.Locale, playful) switch
        {
            (DialogLocales.Polish, true) => "Tryb testowy działa. Mój cyfrowy mózg jeszcze ćwiczy!",
            (DialogLocales.Polish, false) => "Tryb testowy działa. Prawdziwy dialog będzie dostępny później.",
            (DialogLocales.English, true) => "Test mode is working. My digital brain is still warming up!",
            (DialogLocales.English, false) => "Test mode is working. Real conversation will be available later.",
            (DialogLocales.Ukrainian, true) => "Тестовий режим працює. Мій цифровий мозок ще розминається!",
            (DialogLocales.Ukrainian, false) => "Тестовий режим працює. Справжній діалог буде доступний пізніше.",
            _ => throw new AiProviderException("Unsupported locale.")
        };
        return Task.FromResult(new AiDialogReply(text, request.Locale, playful ? Emotion.Happy : Emotion.Neutral));
    }
}
