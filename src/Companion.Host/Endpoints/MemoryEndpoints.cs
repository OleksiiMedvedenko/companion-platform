using Companion.Host.Context;
using Microsoft.Data.Sqlite;

namespace Companion.Host.Endpoints;

public sealed record MemorySwitch(bool? Enabled);

// The owner sees, confirms and deletes everything the companion remembers. Every call returns the new state.
public static class MemoryEndpoints
{
    public static void MapMemoryEndpoints(this WebApplication app)
    {
        app.MapGet("/api/memory", (LocalMemory memory, HttpContext context) => Answer(memory, context, () => { }));
        app.MapPut("/api/memory", (MemorySwitch request, LocalMemory memory, HttpContext context) => request.Enabled is { } on
            ? Answer(memory, context, () => memory.SetEnabled(on)) : Results.BadRequest());
        app.MapPost("/api/memory/{id:long}/confirm", (long id, LocalMemory memory, HttpContext context) => Answer(memory, context, () => memory.Confirm(id)));
        app.MapDelete("/api/memory/{id:long}", (long id, LocalMemory memory, HttpContext context) => Answer(memory, context, () => memory.Forget(id)));
        app.MapDelete("/api/memory", (LocalMemory memory, HttpContext context) => Answer(memory, context, memory.ForgetAll));
    }

    private static IResult Answer(LocalMemory memory, HttpContext context, Action change)
    {
        context.Response.Headers.CacheControl = "no-store";
        try
        {
            change();
            return Results.Ok(memory.Read());
        }
        catch (Exception error) when (error is SqliteException or IOException or UnauthorizedAccessException)
        {
            return Results.StatusCode(StatusCodes.Status503ServiceUnavailable);
        }
    }
}
