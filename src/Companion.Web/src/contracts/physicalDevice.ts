export type PhysicalAction = "arm" | "greet" | "stop";
export type DisplayAck = "applied" | "rejected" | "expired" | "duplicate";
export type DeviceStatus = {
    connected: boolean;
    sessionId: string | null;
    armed: boolean;
    muted: boolean;
    touchCount: number;
    lcdReactionsApplied: number;
    freeHeap: number | null;
    freePsram: number | null;
    lastDisplayAck: DisplayAck | null;
};

const uuid = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
export function isSessionId(value: unknown): value is string {
    return typeof value === "string" && uuid.test(value) && value !== "00000000-0000-0000-0000-000000000000";
}

function integer(value: unknown, maximum: number): value is number {
    return typeof value === "number" && Number.isSafeInteger(value) && value >= 0 && value <= maximum;
}

export function isDeviceStatus(value: unknown): value is DeviceStatus {
    if (!value || typeof value !== "object" || Array.isArray(value)) return false;
    const s = value as Record<string, unknown>;
    const keys = ["connected", "sessionId", "armed", "muted", "touchCount", "lcdReactionsApplied", "freeHeap", "freePsram", "lastDisplayAck"];
    return Object.keys(s).length === keys.length && keys.every((key) => Object.hasOwn(s, key)) &&
        typeof s.connected === "boolean" && typeof s.armed === "boolean" && typeof s.muted === "boolean" &&
        (s.connected ? isSessionId(s.sessionId) : (s.sessionId === null || isSessionId(s.sessionId))) &&
        (s.connected || (!s.armed && s.muted)) &&
        integer(s.touchCount, 256) && integer(s.lcdReactionsApplied, s.touchCount) && (s.freeHeap === null || integer(s.freeHeap, 2147483647)) &&
        (s.freePsram === null || integer(s.freePsram, 2147483647)) &&
        (s.lastDisplayAck === null || s.lastDisplayAck === "applied" || s.lastDisplayAck === "rejected" ||
            s.lastDisplayAck === "expired" || s.lastDisplayAck === "duplicate");
}

export function maySubmit(status: DeviceStatus | null, pending: PhysicalAction | null, action: PhysicalAction): boolean {
    if (!status?.connected || !status.sessionId || pending === "stop") return false;
    if (action === "stop") return true;
    if (pending !== null || status.freeHeap === null || status.freePsram === null) return false;
    return action === "arm" ? !status.armed : status.armed;
}
