import { isDialogResponse, isPersonalityResponse } from "../contracts/dialog.ts";
import type { DialogRequest, DialogResponse, PersonalityResponse } from "../contracts/dialog.ts";

export async function sendDialog(request: DialogRequest, signal: AbortSignal): Promise<DialogResponse> {
    const response = await fetch("/api/chat", {
        method: "POST",
        cache: "no-store",
        signal,
        headers: { Accept: "application/json", "Content-Type": "application/json" },
        body: JSON.stringify(request),
    });
    if (!response.ok && response.status !== 503) throw new Error("Dialogue request failed.");
    const body: unknown = await response.json();
    if (!isDialogResponse(body, request) || (response.status === 503) !== (body.outcome === "busy")) {
        throw new Error("Invalid dialogue response.");
    }
    return body;
}

export async function getPersonality(signal: AbortSignal): Promise<PersonalityResponse> {
    const response = await fetch("/api/personality", { cache: "no-store", signal });
    if (!response.ok) throw new Error("Personality unavailable.");
    const body: unknown = await response.json();
    if (!isPersonalityResponse(body)) throw new Error("Invalid personality response.");
    return body;
}
