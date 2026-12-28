import { steps } from "../../localization/trialMessages.ts";
import type { TrialStep } from "../../localization/trialMessages.ts";

export type TrialStatus = { running: boolean; step: TrialStep | null; secondsLeft: number | null };

export function parseTrial(value: unknown): TrialStatus | null {
    if (!value || typeof value !== "object") return null;
    const { running, step, secondsLeft } = value as Record<string, unknown>;
    const known = steps.find((item) => item === step) ?? null;
    if (typeof running !== "boolean" || (step !== null && known === null) ||
        !(secondsLeft === null || (typeof secondsLeft === "number" && Number.isSafeInteger(secondsLeft) && secondsLeft >= 0))) return null;
    return { running, step: known, secondsLeft };
}

export const timeText = (seconds: number) => `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`;
