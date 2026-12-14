import { isPetState } from "./petState.ts";
import type { PetState } from "./petState.ts";

export const eventTypes = [
    "sensor.head_touch",
    "desktop.login",
    "simulation.idle_check",
    "control.mute",
    "control.unmute",
    "control.stop",
    "control.resume",
] as const;

export type EventType = (typeof eventTypes)[number];
export type SimulationEvent = {
    v: 1;
    id: string;
    correlationId: string;
    type: EventType;
    source: "simulator";
    ts: string;
    payload: Record<string, never> | { zone: 1 | 2 | 3; gesture: "tap" };
};
export type Reaction =
    | { emotion: "happy"; animation: "blush" | "greeting" }
    | { emotion: "neutral"; animation: "lookAround" };
export type ReactionCommand = {
    v: 1;
    id: string;
    correlationId: string;
    type: "device.reaction";
    issuedAt: string;
    ttlMs: 2000;
    outputGeneration: number;
    payload: Reaction;
};
export type Outcome = "applied" | "suppressed" | "duplicate" | "conflict";
export type SimulationResult = {
    eventId: string;
    correlationId: string;
    outcome: Outcome;
    state: PetState;
    reaction: Reaction | null;
    command: ReactionCommand | null;
};

const record = (value: unknown): value is Record<string, unknown> =>
    typeof value === "object" && value !== null && !Array.isArray(value);
const uuid = (value: unknown): value is string =>
    typeof value === "string" &&
    /^[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}$/i.test(value) &&
    value !== "00000000-0000-0000-0000-000000000000";
const utc = (value: unknown): value is string =>
    typeof value === "string" &&
    /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d{1,7})?(?:Z|\+00:00)$/.test(value) &&
    Number.isFinite(Date.parse(value));

function isReaction(value: unknown): value is Reaction {
    return record(value) && (
        (value.emotion === "happy" &&
            (value.animation === "blush" || value.animation === "greeting")) ||
        (value.emotion === "neutral" && value.animation === "lookAround")
    );
}

export function isReactionCommand(value: unknown): value is ReactionCommand {
    return record(value) && value.v === 1 && uuid(value.id) &&
        uuid(value.correlationId) && value.type === "device.reaction" &&
        utc(value.issuedAt) && value.ttlMs === 2000 &&
        typeof value.outputGeneration === "number" &&
        Number.isSafeInteger(value.outputGeneration) &&
        value.outputGeneration >= 0 && isReaction(value.payload);
}

export function isSimulationResult(value: unknown): value is SimulationResult {
    if (!record(value) || !uuid(value.eventId) || !uuid(value.correlationId) ||
        !isPetState(value.state) ||
        typeof value.outcome !== "string" ||
        !["applied", "suppressed", "duplicate", "conflict"].includes(value.outcome)) {
        return false;
    }
    if (value.reaction === null && value.command === null) return true;
    return value.outcome === "applied" && isReaction(value.reaction) &&
        isReactionCommand(value.command) && !value.state.isStopped &&
        value.command.correlationId === value.correlationId &&
        value.command.outputGeneration === value.state.outputGeneration &&
        value.command.payload.emotion === value.reaction.emotion &&
        value.command.payload.animation === value.reaction.animation;
}

export function createEvent(
    type: EventType,
    zone: 1 | 2 | 3 = 1,
    id: () => string = () => crypto.randomUUID(),
    now = new Date(),
): SimulationEvent {
    return {
        v: 1,
        id: id(),
        correlationId: id(),
        type,
        source: "simulator",
        ts: now.toISOString(),
        payload: type === "sensor.head_touch" ? { zone, gesture: "tap" } : {},
    };
}
