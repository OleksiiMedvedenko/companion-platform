import { isSessionId } from "./physicalDevice.ts";

export type TestedCapability = "headTouch" | "camera" | "motion" | "idleMotion";
export type HeadMove = "nod" | "shake" | "left" | "right" | "center";
export type CapabilityRequest = `capability/${TestedCapability}/${"enable" | "disable" | "recover"}` | "camera/capture" | "camera/view/start" | "camera/view/stop" | `motion/${HeadMove}`;
export type Outcome = { id: string; action: string; result: string; reason: string | null };
export type CapabilityState = {
    name: string;
    advertised: boolean;
    implemented: boolean;
    state: "off" | "pending" | "on" | "fault" | "uncertain";
    secondsLeft: number | null;
    busy: boolean;
    fault: string | null;
    lastResult: Outcome | null;
};
export type CapabilityStatus = {
    simulated: boolean;
    connected: boolean;
    sessionId: string | null;
    supported: boolean;
    armed: boolean;
    // Confirmed only by the robot's own answer. Its camera may still be finishing.
    stop: "none" | "pending" | "confirmed";
    capabilities: CapabilityState[];
    headTouch: { count: number; lastZone: number | null; lastHeldMs: number | null };
    camera: { mediaConnected: boolean; snapshotId: string | null; snapshotSecondsLeft: number | null;
        // A robot with an older build has no live view.
        view: "unsupported" | "off" | "starting" | "on"; viewReason: string | null };
};
export type Receipt = { accepted: boolean; reason: string | null; requestId: string | null };

export const photoBytes = 230454;
export const frameBytes = 65536;
const names = ["headTouch", "camera", "motion", "idleMotion", "speaker", "microphone"];
const requests = ["camera/capture", "camera/view/start", "camera/view/stop", "motion/nod", "motion/shake", "motion/left", "motion/right", "motion/center",
    ...["headTouch", "camera", "motion", "idleMotion"].flatMap((name) =>
    ["enable", "disable", "recover"].map((action) => `capability/${name}/${action}`))];

export function isCapabilityRequest(value: unknown): value is CapabilityRequest {
    return typeof value === "string" && requests.includes(value);
}

function shape(value: unknown, keys: string[]): Record<string, unknown> | null {
    if (!value || typeof value !== "object" || Array.isArray(value)) return null;
    return Object.keys(value).length === keys.length && keys.every((key) => Object.hasOwn(value, key))
        ? value as Record<string, unknown> : null;
}
const flag = (value: unknown) => typeof value === "boolean";
const text = (value: unknown) => typeof value === "string" && /^[a-zA-Z]{1,24}$/.test(value);
const integer = (value: unknown, maximum: number) =>
    typeof value === "number" && Number.isSafeInteger(value) && value >= 0 && value <= maximum;

function isOutcome(value: unknown): value is Outcome {
    const o = shape(value, ["id", "action", "result", "reason"]);
    return o !== null && isSessionId(o.id) && text(o.action) && text(o.result) && (o.reason === null || text(o.reason));
}

function isCapabilityState(value: unknown, name: string | undefined): value is CapabilityState {
    const s = shape(value, ["name", "advertised", "implemented", "state", "secondsLeft", "busy", "fault", "lastResult"]);
    return s !== null && s.name === name && flag(s.advertised) && flag(s.implemented) && flag(s.busy) &&
        ["off", "pending", "on", "fault", "uncertain"].some((state) => state === s.state) &&
        (s.state === "on" ? integer(s.secondsLeft, 3600) : s.secondsLeft === null) &&
        (s.fault === null || text(s.fault)) && (s.lastResult === null || isOutcome(s.lastResult));
}

export function isCapabilityStatus(value: unknown): value is CapabilityStatus {
    const s = shape(value, ["simulated", "connected", "sessionId", "supported", "armed", "stop", "capabilities", "headTouch", "camera"]);
    const touch = shape(s?.headTouch, ["count", "lastZone", "lastHeldMs"]);
    const camera = shape(s?.camera, ["mediaConnected", "snapshotId", "snapshotSecondsLeft", "view", "viewReason"]);
    return s !== null && touch !== null && camera !== null &&
        flag(s.simulated) && flag(s.connected) && flag(s.supported) && flag(s.armed) &&
        (s.connected ? isSessionId(s.sessionId) : s.sessionId === null && !s.supported && !s.armed) &&
        ["none", "pending", "confirmed"].some((stop) => stop === s.stop) && (s.connected || s.stop === "none") &&
        Array.isArray(s.capabilities) && s.capabilities.length === names.length &&
        s.capabilities.every((item, index) => isCapabilityState(item, names[index])) &&
        integer(touch.count, 256) && (touch.lastZone === null || (integer(touch.lastZone, 3) && touch.lastZone !== 0)) &&
        (touch.lastHeldMs === null || integer(touch.lastHeldMs, 10000)) && flag(camera.mediaConnected) &&
        (camera.snapshotId === null ? camera.snapshotSecondsLeft === null
            : isSessionId(camera.snapshotId) && integer(camera.snapshotSecondsLeft, 60)) &&
        ["unsupported", "off", "starting", "on"].some((view) => view === camera.view) && (camera.viewReason === null || text(camera.viewReason));
}

export function isReceipt(value: unknown, accepted: boolean): value is Receipt {
    const r = shape(value, ["accepted", "reason", "requestId"]);
    return r !== null && r.accepted === accepted &&
        (accepted ? r.reason === null && isSessionId(r.requestId) : text(r.reason) && r.requestId === null);
}
