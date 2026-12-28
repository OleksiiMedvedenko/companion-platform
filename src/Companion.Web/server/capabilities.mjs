import { request } from "node:http";

export const uuid = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
export const snapshotBytes = 230454;
export const capabilityActions = [...["headTouch", "camera", "motion", "idleMotion"].flatMap((name) =>
    ["enable", "disable", "recover"].map((action) => `capability/${name}/${action}`)),
"camera/capture", "motion/nod", "motion/shake", "motion/left", "motion/right", "motion/center"];

const names = ["headTouch", "camera", "motion", "idleMotion", "speaker", "microphone"];
const states = new Set(["off", "pending", "on", "fault", "uncertain"]);
const stops = new Set(["none", "pending", "confirmed"]);
const faults = new Set(["initFailed", "hardware", "timeout", "powerLimit"]);
const actions = new Set(["enable", "disable", "recover", "capture", "move"]);
const results = new Set(["pending", "running", "applied", "completed", "rejected", "expired", "duplicate", "noAck", "canceled", "failed", "ended"]);
const refusals = new Set(["notConnected", "notSupported", "notAdvertised", "notImplemented", "sessionChanged", "sessionLimit", "off",
    "disarmed", "notReady", "uncertain", "pending", "notFaulted", "busy", "faulted", "alreadyOn", "mediaUnavailable", "muted"]);
// Device and Host reasons are short identifiers, never free text.
const reason = /^[a-zA-Z]{1,24}$/;

function check(condition) { if (!condition) throw new Error("Invalid capability status"); }
const integer = (value, maximum) => Number.isSafeInteger(value) && value >= 0 && value <= maximum;

// Known fields only. Anything unexpected makes the whole status unavailable.
export function projectCapabilities(body) {
    const { simulated, connected, sessionId, supported, armed, stop, capabilities, headTouch, camera } = body;
    check([simulated, connected, supported, armed].every((value) => typeof value === "boolean"));
    check(connected ? typeof sessionId === "string" && uuid.test(sessionId) : sessionId === null && !supported && !armed);
    check(stops.has(stop) && (connected || stop === "none"));
    check(Array.isArray(capabilities) && capabilities.length === names.length);
    check(integer(headTouch.count, 256) && (headTouch.lastZone === null || (integer(headTouch.lastZone, 3) && headTouch.lastZone > 0)) &&
        (headTouch.lastHeldMs === null || integer(headTouch.lastHeldMs, 10000)));
    check(typeof camera.mediaConnected === "boolean" && (camera.snapshotId === null
        ? camera.snapshotSecondsLeft === null
        : uuid.test(camera.snapshotId) && integer(camera.snapshotSecondsLeft, 60)));
    return {
        simulated, connected, sessionId, supported, armed, stop,
        capabilities: capabilities.map((item, index) => {
            const { name, advertised, implemented, state, secondsLeft, busy, fault, lastResult: last } = item;
            check(name === names[index] && [advertised, implemented, busy].every((value) => typeof value === "boolean"));
            check(states.has(state) && (state === "on" ? integer(secondsLeft, 3600) : secondsLeft === null));
            check(fault === null || faults.has(fault));
            check(last === null || (uuid.test(last.id) && actions.has(last.action) && results.has(last.result) &&
                (last.reason === null || reason.test(last.reason))));
            return { name, advertised, implemented, state, secondsLeft, busy, fault,
                lastResult: last === null ? null : { id: last.id, action: last.action, result: last.result, reason: last.reason } };
        }),
        headTouch: { count: headTouch.count, lastZone: headTouch.lastZone, lastHeldMs: headTouch.lastHeldMs },
        camera: { mediaConnected: camera.mediaConnected, snapshotId: camera.snapshotId, snapshotSecondsLeft: camera.snapshotSecondsLeft },
    };
}

export function projectReceipt(status, body) {
    const accepted = status === 202;
    if ((!accepted && status !== 409) || body?.accepted !== accepted ||
        !(accepted ? body.reason === null && uuid.test(body.requestId) : refusals.has(body.reason) && body.requestId === null)) return null;
    return { accepted, reason: body.reason, requestId: body.requestId };
}

function isPhoto(bytes) {
    return Buffer.isBuffer(bytes) && bytes.length === snapshotBytes && bytes.toString("latin1", 0, 2) === "BM" &&
        bytes.readUInt32LE(2) === snapshotBytes && bytes.readUInt32LE(10) === 54 &&
        bytes.readInt32LE(18) === 320 && bytes.readInt32LE(22) === 240 && bytes.readUInt16LE(28) === 24;
}

export function isSnapshot(result) {
    return result?.status === 200 && result.type === "image/bmp" && uuid.test(result.id) && isPhoto(result.bytes);
}

// The only binary route. Bytes stay in memory and only an exact image is accepted.
export function requestSnapshot(token, session) {
    return new Promise((resolve, reject) => {
        const upstream = request({
            hostname: "127.0.0.1", port: 5080, path: "/device/operator/camera/snapshot", method: "GET", agent: false,
            headers: { Authorization: `Bearer ${token}`, Accept: "image/bmp", "X-Companion-Session": session },
        }, (response) => {
            const { statusCode: status, headers } = response;
            if (status !== 200) { response.resume(); resolve({ status }); return; }
            if (headers["content-type"] !== "image/bmp" || headers["content-length"] !== String(snapshotBytes)) {
                upstream.destroy(new Error("Invalid snapshot")); return;
            }
            const chunks = [];
            let length = 0;
            response.on("data", (chunk) => {
                length += chunk.length;
                if (length > snapshotBytes) upstream.destroy(new Error("Snapshot too large"));
                else chunks.push(chunk);
            });
            response.on("error", reject);
            response.on("end", () => resolve({ status, type: headers["content-type"], id: headers["x-companion-snapshot"], bytes: Buffer.concat(chunks) }));
        });
        const deadline = setTimeout(() => upstream.destroy(new Error("Snapshot deadline")), 3000);
        upstream.on("error", reject);
        upstream.on("close", () => clearTimeout(deadline));
        upstream.end();
    });
}
