import { expressions } from "../features/face/faceModel.ts";
import type { Expression } from "../features/face/faceModel.ts";

export type PhysicalAction = "arm" | "greet" | "stop" | "dialog-on" | "dialog-off" | `expression/${Expression}`;
export type SceneAction = "talk-on" | "talk-off" | `look/${"pixel" | "soft"}/${string}` | `stick/${number}/${number}`;
export function isSceneAction(value: unknown): value is SceneAction {
    return value === "talk-on" || value === "talk-off" || (typeof value === "string" && /^(look\/(pixel|soft)\/[0-9A-F]{6}|stick\/(\d|[1-9]\d|1\d\d|200)\/(\d|[1-9]\d|1\d\d|200))$/.test(value));
}
const sources = ["own", "touch", "hub"] as const;
const rests = ["awake", "resting", "asleep"] as const;
const moves = ["none", "look", "pet", "drowsy", "nod", "shake", "turn", "center", "steer"] as const;
const feelings = ["pleased", "enough", "annoyed", "offended"] as const;
// What the robot itself says it shows and does.
export type RobotReport = {
    pose: Expression; source: (typeof sources)[number]; talking: boolean; rest: (typeof rests)[number]; move: (typeof moves)[number];
    feeling: (typeof feelings)[number]; pets: number; // how petting feels, and how often it was petted since power on
};
export type ExpressionResult = "awaitingAck" | DisplayAck | "canceled";
export type ExpressionStatus = { pose: Expression; result: ExpressionResult };
const expressionResults = ["awaitingAck", "applied", "rejected", "expired", "duplicate", "canceled"] as const;

export function isExpression(value: unknown): value is Expression {
    return typeof value === "string" && expressions.some((pose) => pose === value);
}
export function isPhysicalAction(value: unknown): value is PhysicalAction {
    return value === "arm" || value === "greet" || value === "stop" || value === "dialog-on" || value === "dialog-off" ||
        (typeof value === "string" && value.startsWith("expression/") && isExpression(value.slice(11)));
}
function isExpressionStatus(value: unknown): value is ExpressionStatus {
    if (!value || typeof value !== "object" || Array.isArray(value)) return false;
    const s = value as Record<string, unknown>;
    return Object.keys(s).length === 2 && isExpression(s.pose) && expressionResults.some((result) => result === s.result);
}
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
    expressionsSupported: boolean;
    expressionReady: boolean;
    lastExpression: ExpressionStatus | null;
    dialogExpressions: boolean;
    sceneSupported: boolean;
    stickSupported: boolean;
    robot: RobotReport | null;
};

const uuid = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
export function isSessionId(value: unknown): value is string {
    return typeof value === "string" && uuid.test(value) && value !== "00000000-0000-0000-0000-000000000000";
}

function integer(value: unknown, maximum: number): value is number {
    return typeof value === "number" && Number.isSafeInteger(value) && value >= 0 && value <= maximum;
}

function isRobotReport(value: unknown): value is RobotReport {
    if (!value || typeof value !== "object" || Array.isArray(value)) return false;
    const r = value as Record<string, unknown>;
    return Object.keys(r).length === 7 && isExpression(r.pose) && typeof r.talking === "boolean" &&
        sources.some((item) => item === r.source) && rests.some((item) => item === r.rest) && moves.some((item) => item === r.move) &&
        feelings.some((item) => item === r.feeling) && integer(r.pets, 4294967295);
}

export function isDeviceStatus(value: unknown): value is DeviceStatus {
    if (!value || typeof value !== "object" || Array.isArray(value)) return false;
    const s = value as Record<string, unknown>;
    const keys = ["connected", "sessionId", "armed", "muted", "touchCount", "lcdReactionsApplied", "freeHeap", "freePsram", "lastDisplayAck", "expressionsSupported", "expressionReady", "lastExpression", "dialogExpressions", "sceneSupported", "stickSupported", "robot"];
    return Object.keys(s).length === keys.length && keys.every((key) => Object.hasOwn(s, key)) &&
        typeof s.connected === "boolean" && typeof s.armed === "boolean" && typeof s.muted === "boolean" &&
        (s.connected ? isSessionId(s.sessionId) : (s.sessionId === null || isSessionId(s.sessionId))) &&
        (s.connected || (!s.armed && s.muted)) &&
        integer(s.touchCount, 256) && integer(s.lcdReactionsApplied, s.touchCount) && (s.freeHeap === null || integer(s.freeHeap, 2147483647)) &&
        (s.freePsram === null || integer(s.freePsram, 2147483647)) &&
        typeof s.expressionsSupported === "boolean" && typeof s.expressionReady === "boolean" &&
        (s.connected || !s.expressionsSupported) &&
        typeof s.sceneSupported === "boolean" && (s.connected || !s.sceneSupported) &&
        typeof s.stickSupported === "boolean" && (s.sceneSupported || !s.stickSupported) &&
        (s.robot === null || (s.sceneSupported && isRobotReport(s.robot))) &&
        typeof s.dialogExpressions === "boolean" && (s.connected || !s.dialogExpressions) &&
        (s.expressionsSupported || (!s.expressionReady && s.lastExpression === null)) &&
        (s.lastExpression === null || isExpressionStatus(s.lastExpression)) &&
        (!s.expressionReady || (s.connected && s.armed && s.lastExpression?.result !== "awaitingAck")) &&
        (s.lastDisplayAck === null || s.lastDisplayAck === "applied" || s.lastDisplayAck === "rejected" ||
            s.lastDisplayAck === "expired" || s.lastDisplayAck === "duplicate");
}

export function maySubmit(status: DeviceStatus | null, pending: PhysicalAction | null, action: PhysicalAction): boolean {
    if (!isPhysicalAction(action) || !status?.connected || !status.sessionId || pending === "stop") return false;
    if (action === "stop") return true;
    if (pending !== null || status.freeHeap === null || status.freePsram === null) return false;
    if (action === "arm") return !status.armed;
    if (action === "greet") return status.armed;
    if (action === "dialog-off") return true;
    if (action === "dialog-on") return status.armed && !status.muted && status.expressionsSupported && status.expressionReady;
    return status.armed && status.expressionsSupported && status.expressionReady;
}
