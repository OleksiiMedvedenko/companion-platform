import type { PetState } from "../../contracts/petState.ts";
import type { ReactionCommand, SimulationEvent, SimulationResult } from "../../contracts/simulation.ts";
import type { Expression } from "../face/faceModel.ts";

export type ActiveReaction = {
    command: ReactionCommand;
    deadline: number;
    revision: number;
};

export function selectReaction(
    event: SimulationEvent,
    result: SimulationResult,
    confirmed: PetState,
    sentAt: number,
    monotonicNow: number,
    utcNow: number,
): ActiveReaction | null {
    const command = result.command;
    if (event.type.startsWith("control.") || result.outcome !== "applied" ||
        result.eventId !== event.id || result.correlationId !== event.correlationId ||
        !command || command.correlationId !== event.correlationId ||
        result.state.isStopped || confirmed.isStopped ||
        command.outputGeneration !== result.state.outputGeneration ||
        command.outputGeneration !== confirmed.outputGeneration ||
        result.state.revision !== confirmed.revision) return null;
    const age = utcNow - Date.parse(command.issuedAt);
    const elapsed = monotonicNow - sentAt;
    if (!Number.isFinite(age) || age < 0 || !Number.isFinite(elapsed) || elapsed < 0) {
        return null;
    }
    const remaining = command.ttlMs - Math.max(age, elapsed);
    return remaining > 0 ? {
        command,
        deadline: monotonicNow + remaining,
        revision: confirmed.revision,
    } : null;
}

export function retainReaction(
    active: ActiveReaction | null,
    state: PetState,
    now: number,
): ActiveReaction | null {
    return active && !state.isStopped &&
        state.outputGeneration === active.command.outputGeneration &&
        state.revision === active.revision && now < active.deadline ? active : null;
}

export function reactionExpression(active: ActiveReaction | null): Expression {
    switch (active?.command.payload.animation) {
        case "blush": return "affection";
        case "greeting": return "happy";
        case "lookAround": return "curious";
        default: return "neutral";
    }
}
