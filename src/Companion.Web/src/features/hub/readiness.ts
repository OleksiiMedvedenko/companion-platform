import type { Locale } from "../../localization/messages.ts";

const models = ["test", "ready", "notLoaded", "missing", "offline"] as const;
const locales: readonly Locale[] = ["uk-UA", "pl-PL", "en-US"];
export type HostReadiness = { model: (typeof models)[number]; voices: Locale[]; pairingDays: number | null };

export function parseReadiness(value: unknown): HostReadiness | null {
    if (!value || typeof value !== "object" || Array.isArray(value)) return null;
    const { model, voices, pairingDays } = value as Record<string, unknown>;
    const known = models.find((item) => item === model);
    if (!known || !Array.isArray(voices) || !voices.every((voice) => locales.includes(voice as Locale)) ||
        !(pairingDays === null || (typeof pairingDays === "number" && Number.isSafeInteger(pairingDays) && pairingDays >= 0))) return null;
    return { model: known, voices: voices as Locale[], pairingDays };
}

// What Studio knows at this moment. null means "not known yet".
export type ReadyInput = {
    pc: "online" | "checking" | "offline"; held: boolean; host: HostReadiness | null;
    robot: { connected: boolean; faces: boolean } | null; capabilities: boolean | null; disabled: boolean;
};
export type LineId = "pc" | "held" | "model" | "voices" | "robot" | "build" | "pairing";
export type LineState = "ok" | "wait" | "warn" | "bad";
export type Advice = "pcOffline" | "held" | "modelNotLoaded" | "modelMissing" | "modelOffline" | "voicesMissing" |
    "robotOff" | "robotDisabled" | "buildOld" | "pairingSoon" | "pairingOver";
export type ReadyLine = { id: LineId; state: LineState; advice: Advice | null };

const line = (id: LineId, state: LineState, advice: Advice | null = null): ReadyLine => ({ id, state, advice });
const modelLines = {
    test: line("model", "ok"), ready: line("model", "ok"), notLoaded: line("model", "warn", "modelNotLoaded"),
    missing: line("model", "bad", "modelMissing"), offline: line("model", "bad", "modelOffline"),
};

export function readyLines({ pc, held, host, robot, capabilities, disabled }: ReadyInput): ReadyLine[] {
    if (pc !== "online") return [pc === "checking" ? line("pc", "wait") : line("pc", "bad", "pcOffline")];
    const lines = [line("pc", "ok")];
    if (held) lines.push(line("held", "bad", "held"));
    lines.push(host ? modelLines[host.model] : line("model", "wait"));
    lines.push(!host ? line("voices", "wait") : locales.every((item) => host.voices.includes(item)) ? line("voices", "ok") : line("voices", "warn", "voicesMissing"));
    if (disabled) return [...lines, line("robot", "bad", "robotDisabled")];
    lines.push(!robot ? line("robot", "wait") : robot.connected ? line("robot", "ok") : line("robot", "bad", "robotOff"));
    if (robot?.connected) lines.push(!robot.faces ? line("build", "bad", "buildOld") : capabilities === null ? line("build", "wait") :
        capabilities ? line("build", "ok") : line("build", "warn", "buildOld"));
    if (host && host.pairingDays !== null) lines.push(host.pairingDays === 0 ? line("pairing", "warn", "pairingOver") :
        host.pairingDays <= 3 ? line("pairing", "warn", "pairingSoon") : line("pairing", "ok"));
    return lines;
}

// Warnings do not block. Everything unknown or broken does.
export const canStart = (lines: ReadyLine[]) =>
    lines.some((item) => item.id === "build") && lines.every((item) => item.state === "ok" || item.state === "warn");
