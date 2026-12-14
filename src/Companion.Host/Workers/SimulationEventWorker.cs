using Companion.Application.Simulation;

namespace Companion.Host.Workers;

public sealed class SimulationEventWorker(SimulationEventQueue queue) : BackgroundService
{
    protected override Task ExecuteAsync(CancellationToken stoppingToken) => queue.RunAsync(stoppingToken);
}
