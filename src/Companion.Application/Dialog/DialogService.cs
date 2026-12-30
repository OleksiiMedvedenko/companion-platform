using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;

namespace Companion.Application.Dialog;

public sealed class DialogService(IAiProvider provider, LanguageRouter router,
    PersonalityProfile personality, SimulationService simulation, DialogDeadline? deadline = null, Random? random = null,
    ICompanionMemory? memory = null) : IDisposable
{
    public const int MaximumInputLength = 600;
    public const int MaximumReplyLength = 600;
    private readonly SemaphoreSlim _turn = new(1, 1);

    public async Task<DialogResult> ReplyAsync(DialogInput input, CancellationToken cancellationToken)
    {
        cancellationToken.ThrowIfCancellationRequested();
        var selection = router.Select(input.Text, input.Mode, input.TutorLocale,
            input.LastReliableLocale, personality.DefaultLocale);
        var permission = simulation.GetDialogPermission();
        if (!permission.Allowed)
        {
            return Result(DialogOutcome.Suppressed);
        }

        if (!_turn.Wait(0, cancellationToken))
        {
            return Result(DialogOutcome.Busy);
        }

        try
        {
            if (simulation.GetDialogPermission() != permission)
            {
                return Result(DialogOutcome.Suppressed);
            }

            using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
            timeout.CancelAfter((deadline ?? DialogDeadline.Default).ProviderTimeout);
            AiDialogReply? reply = null;
            try
            {
                reply = await provider.GenerateAsync(new(input.Text, selection.Locale, personality,
                    input.AllowHumor && input.TutorLocale is null, input.History, simulation.GetState().Mood,
                    memory?.Recall(input.Text)), timeout.Token);
            }
            catch (AiProviderException)
            {
                // Provider details are not part of the public response.
            }
            catch (OperationCanceledException) when (!cancellationToken.IsCancellationRequested && timeout.IsCancellationRequested)
            {
            }

            cancellationToken.ThrowIfCancellationRequested();
            if (simulation.GetDialogPermission() != permission)
            {
                return Result(DialogOutcome.Suppressed);
            }

            if (timeout.IsCancellationRequested || reply is null || string.IsNullOrWhiteSpace(reply.Text)
                || reply.Text.Length > MaximumReplyLength || reply.Locale != selection.Locale
                || !Enum.IsDefined(reply.Emotion))
            {
                var fallback = selection.Locale switch
                {
                    DialogLocales.Polish => "Nie mogę teraz odpowiedzieć. Spróbuj ponownie.",
                    DialogLocales.English => "I cannot reply right now. Please try again.",
                    _ => "Зараз не можу відповісти. Спробуй ще раз."
                };
                return Result(DialogOutcome.Fallback, fallback, Emotion.Neutral);
            }

            if (reply.Memory is { } change && !reply.Hurt) memory?.Apply(change, input.Text);
            return Result(DialogOutcome.Completed, reply.Text, reply.Hurt ? Hurt() : reply.Emotion);
        }
        finally
        {
            _turn.Release();
        }

        Emotion Hurt()
        {
            var face = HurtPolicy.Select(simulation.GetState().Mood, random ?? Random.Shared);
            simulation.Process(new(Guid.NewGuid(), input.CorrelationId, DateTimeOffset.UtcNow, PetEventKind.Hurt), CancellationToken.None);
            return face;
        }

        DialogResult Result(DialogOutcome outcome, string? text = null, Emotion? emotion = null) =>
            new(input.CorrelationId, outcome, provider.Name, selection, text, emotion);
    }

    public void Dispose() => _turn.Dispose();
}
