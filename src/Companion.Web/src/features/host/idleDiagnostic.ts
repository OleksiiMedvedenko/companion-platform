import type { EventType, SimulationResult } from "../../contracts/simulation.ts";

export type IdleDiagnostic =
    | "idleBlocked"
    | "idleQuiet"
    | "idleAccepted"
    | "idleNotDisplayed";

export function idleDiagnostic(
    type: EventType,
    result: Pick<SimulationResult, "outcome" | "command">,
    acceptedForDisplay: boolean,
): IdleDiagnostic | null {
    if (type !== "simulation.idle_check") return null;
    if (result.outcome === "suppressed") return "idleBlocked";
    if (result.outcome !== "applied") return null;
    if (result.command === null) return "idleQuiet";
    return acceptedForDisplay ? "idleAccepted" : "idleNotDisplayed";
}
