import type { PetState } from "../contracts/petState";
import { isPetState } from "../contracts/petState";

export async function getPetState(signal: AbortSignal): Promise<PetState> {
    const response = await fetch("/api/state", {
        signal,
        cache: "no-store",
        headers: { Accept: "application/json" },
    });
    if (!response.ok)
        throw new Error(`State request failed (${response.status}).`);
    const body: unknown = await response.json();
    if (!isPetState(body)) throw new Error("Invalid state response.");
    return body;
}
