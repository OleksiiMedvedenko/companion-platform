using Companion.Application.Dialog;
using Companion.Host.Contracts;
using Companion.Host.Device;
using Companion.Domain.Dialog;
using Microsoft.AspNetCore.Mvc;

namespace Companion.Host.Endpoints;

public static class DialogEndpoints
{
    public static void MapDialogEndpoints(this WebApplication app)
    {
        app.MapPost("/api/chat", Reply).WithMetadata(new RequestSizeLimitAttribute(DialogRequestValidator.MaximumBodySize));
        app.MapGet("/api/personality", GetPersonality);
    }

    private static IResult GetPersonality(PersonalityProfile profile, IAiProvider provider, HttpContext context)
    {
        context.Response.Headers.CacheControl = "no-store";
        return Results.Ok(new { v = 1, provider = provider.Name, profile });
    }

    private static async Task<IResult> Reply(DialogRequest request, DialogService service,
        HttpContext context, ILogger<DialogService> logger, CancellationToken cancellationToken)
    {
        context.Response.Headers.CacheControl = "no-store";
        if (!DialogRequestValidator.TryNormalize(request, out var input, out var errors))
        {
            return Results.ValidationProblem(errors);
        }

        var gateway = context.RequestServices.GetService<DeviceGateway>();
        var permission = gateway?.CaptureDialogPermission();
        var result = await service.ReplyAsync(input!, cancellationToken);
        if (!cancellationToken.IsCancellationRequested) gateway?.CompleteDialog(permission, result);
        logger.LogInformation("Dialog {CorrelationId} completed with {Outcome} in {Locale}",
            result.CorrelationId, result.Outcome, result.Language.Locale);
        return result.Outcome == DialogOutcome.Busy
            ? Results.Json(result, statusCode: StatusCodes.Status503ServiceUnavailable)
            : Results.Ok(result);
    }
}
