using Companion.Application.Simulation;
using Companion.Host.Voice;
using Microsoft.AspNetCore.Http.Features;

namespace Companion.Host.Endpoints;

public static class TranscriptionEndpoints
{
    public static void MapTranscriptionEndpoints(this WebApplication app)
    {
        app.MapGet("/api/stt", (LocalTranscriber stt, HttpContext context) =>
        {
            context.Response.Headers.CacheControl = "no-store";
            return Results.Ok(new { available = stt.Available, maxSeconds = 15 });
        });
        app.MapPost("/api/stt", async (HttpContext context, LocalTranscriber stt,
            SimulationService simulation, CancellationToken cancellationToken) =>
        {
            context.Response.Headers.CacheControl = "no-store";
            var limit = context.Features.Get<IHttpMaxRequestBodySizeFeature>();
            if (limit is { IsReadOnly: false }) limit.MaxRequestBodySize = 480044;
            var permission = simulation.GetDialogPermission();
            var language = context.Request.Query["language"].ToString();
            var length = context.Request.ContentLength;
            if (!permission.Allowed || !stt.Available || language is not ("auto" or "uk" or "pl" or "en") ||
                !string.Equals(context.Request.ContentType, "audio/wav", StringComparison.OrdinalIgnoreCase) ||
                length is null or < 44 or > 480044) return Results.BadRequest();
            var wav = new byte[(int)length.Value];
            await context.Request.Body.ReadExactlyAsync(wav, cancellationToken);
            if (!wav.AsSpan(0, 4).SequenceEqual("RIFF"u8) || !wav.AsSpan(8, 4).SequenceEqual("WAVE"u8))
                return Results.BadRequest();
            var result = await stt.TranscribeAsync(wav, language, cancellationToken);
            if (simulation.GetDialogPermission() != permission)
                return Results.StatusCode(StatusCodes.Status403Forbidden);
            if (result?.Error == "language_uncertain")
                return Results.UnprocessableEntity(new { error = "language_uncertain" });
            return result is null
                ? Results.StatusCode(StatusCodes.Status503ServiceUnavailable) : Results.Ok(result);
        });
    }
}
