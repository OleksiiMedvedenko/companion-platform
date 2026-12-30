namespace Companion.Host.Voice;

public sealed class TranscriberWarmup(LocalTranscriber transcriber) : BackgroundService
{
    protected override Task ExecuteAsync(CancellationToken stoppingToken) => transcriber.WarmAsync(stoppingToken);
}
