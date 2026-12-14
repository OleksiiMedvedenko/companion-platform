using Companion.Application.Simulation;
using Companion.Host.Contracts;

namespace Companion.Host.Endpoints;

public static class SimulationEndpoints
{
    public static void MapSimulationEndpoints(this WebApplication app)
    {
        var group = app.MapGroup("/api");
        group.MapGet("/state", (SimulationService service) => Results.Ok(service.GetState()));
        group.MapPost("/sim/events", Submit);
    }

    private static async Task<IResult> Submit(
        SimulationEventRequest request,
        SimulationEventQueue queue,
        ILogger<SimulationService> logger,
        CancellationToken cancellationToken)
    {
        if (!SimulationEventValidator.TryNormalize(request, out var input, out var errors))
        {
            return Results.ValidationProblem(errors);
        }

        var result = await queue.SubmitAsync(input!, cancellationToken);
        if (result is null)
        {
            return Results.Problem(statusCode: StatusCodes.Status503ServiceUnavailable,
                title: "Simulation queue unavailable",
                detail: "The event was not accepted. Retry the same event ID after a short delay.");
        }

        logger.LogInformation("Simulation event {EventId} ({CorrelationId}) completed with {Outcome}",
            result.EventId, result.CorrelationId, result.Outcome);

        return result.Outcome == EventOutcome.Conflict
            ? Results.Conflict(result)
            : Results.Ok(result);
    }
}
