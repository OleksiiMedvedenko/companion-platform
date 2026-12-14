export type PetState = {
    mood: number;
    boredom: number;
    emotion: "neutral" | "happy";
    revision: number;
    isMuted: boolean;
    isStopped: boolean;
    outputGeneration: number;
    privacyMode: "guest";
    deviceMode: "simulated";
};

export function isPetState(value: unknown): value is PetState {
    if (typeof value !== "object" || value === null) return false;
    const state = value as Record<string, unknown>;
    const score = (v: unknown) =>
        typeof v === "number" && Number.isInteger(v) && v >= 0 && v <= 100;
    const counter = (v: unknown) =>
        typeof v === "number" && Number.isSafeInteger(v) && v >= 0;
    return (
        score(state.mood) &&
        score(state.boredom) &&
        counter(state.revision) &&
        counter(state.outputGeneration) &&
        (state.emotion === "neutral" || state.emotion === "happy") &&
        typeof state.isMuted === "boolean" &&
        typeof state.isStopped === "boolean" &&
        state.privacyMode === "guest" &&
        state.deviceMode === "simulated"
    );
}
