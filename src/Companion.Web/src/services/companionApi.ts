import { isPetState } from "../contracts/petState.ts";
import type { PetState } from "../contracts/petState.ts";
import { isSimulationResult } from "../contracts/simulation.ts";
import type { SimulationEvent, SimulationResult } from "../contracts/simulation.ts";

export async function getPetState(signal: AbortSignal): Promise<PetState> {
    const response = await fetch("/api/state", {
        signal,
        cache: "no-store",
        headers: { Accept: "application/json" },
    });
    if (!response.ok) throw new Error(`State request failed (${response.status}).`);
    const body: unknown = await response.json();
    if (!isPetState(body)) throw new Error("Invalid state response.");
    return body;
}

export async function sendSimulationEvent(
    event: SimulationEvent,
    signal: AbortSignal,
): Promise<SimulationResult> {
    const response = await fetch("/api/sim/events", {
        method: "POST",
        signal,
        cache: "no-store",
        headers: {
            Accept: "application/json",
            "Content-Type": "application/json",
        },
        body: JSON.stringify(event),
    });
    if (!response.ok && response.status !== 409) {
        throw new Error(`Event request failed (${response.status}).`);
    }
    const body: unknown = await response.json();
    if (!isSimulationResult(body) || body.eventId !== event.id ||
        body.correlationId !== event.correlationId ||
        (response.status === 409) !== (body.outcome === "conflict")) {
        throw new Error("Invalid event response.");
    }
    return body;
}
