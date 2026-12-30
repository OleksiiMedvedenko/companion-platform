using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;

namespace Companion.Host.Providers;

// The first request after a start reads the model from RAM and the whole prompt. It runs before the user speaks.
public sealed class ModelWarmup(OllamaOptions options, ModelReadiness readiness, IAiProvider provider,
    PersonalityProfile personality) : BackgroundService
{
    protected override async Task ExecuteAsync(CancellationToken stoppingToken)
    {
        if (!options.LlamaServer) return;
        for (var attempt = 0; attempt < 180; attempt++)
        {
            if (await readiness.ReadAsync(stoppingToken) == ModelReadiness.Ready)
            {
                using var timeout = CancellationTokenSource.CreateLinkedTokenSource(stoppingToken);
                timeout.CancelAfter(TimeSpan.FromSeconds(60));
                try { await provider.GenerateAsync(new("Привіт!", DialogLocales.Ukrainian, personality, true), timeout.Token); }
                catch (Exception error) when (error is AiProviderException or OperationCanceledException) { }
                return;
            }
            await Task.Delay(TimeSpan.FromSeconds(1), stoppingToken);
        }
    }
}
