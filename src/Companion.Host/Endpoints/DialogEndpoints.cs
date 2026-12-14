using Companion.Application.Dialog;
using Companion.Host.Contracts;

namespace Companion.Host.Endpoints;

public static class DialogEndpoints
{
    public static void MapDialogEndpoints(this WebApplication app) => app.MapPost("/api/chat", Reply);

    private static async Task<IResult> Reply(DialogRequest request, DialogService service,
        HttpContext context, ILogger<DialogService> logger, CancellationToken cancellationToken)
    {
        context.Response.Headers.CacheControl = "no-store";
        if (!DialogRequestValidator.TryNormalize(request, out var input, out var errors))
        {
            return Results.ValidationProblem(errors);
        }

        var result = await service.ReplyAsync(input!, cancellationToken);
        logger.LogInformation("Dialog {CorrelationId} completed with {Outcome} in {Locale}",
            result.CorrelationId, result.Outcome, result.Language.Locale);
        return result.Outcome == DialogOutcome.Busy
            ? Results.Json(result, statusCode: StatusCodes.Status503ServiceUnavailable)
            : Results.Ok(result);
    }
}
