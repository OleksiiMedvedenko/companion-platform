import { readFileSync, statSync } from "node:fs";
import { request } from "node:http";
import { isAbsolute } from "node:path";
import { capabilityActions, frameNumber, isFrame, isSnapshot, projectCapabilities, projectReceipt, requestFrame, requestSnapshot, uuid } from "./capabilities.mjs";

const origin = "http://127.0.0.1:5173";
const prefix = "/api/physical-device/";
const poses = ["neutral", "happy", "affection", "sad", "angry", "sleepy", "surprised", "curious", "shy", "wink", "skeptical", "thinking", "crying", "offended"];
const snapshotPath = "camera/snapshot", framePath = "camera/frame";
const reads = new Map([["status", "physical-status"], ["capabilities", "capabilities"]]);
const capabilityRequests = new Set(capabilityActions);
const actions = new Set([...reads.keys(), "arm", "greet", "stop", "dialog-on", "dialog-off",
    ...poses.map((pose) => `expression/${pose}`), ...capabilityActions]);
// How the face looks and when the voice of the PC sounds. They never wait for or hold up a command.
const look = /^look\/(pixel|soft)\/[0-9A-F]{6}$/;
// How far the joystick is pushed, 100 is the middle.
const stick = /^stick\/(\d|[1-9]\d|1\d\d|200)\/(\d|[1-9]\d|1\d\d|200)$/;
const isScene = (action) => action === "talk-on" || action === "talk-off" || look.test(action) || stick.test(action);
const isAction = (action) => actions.has(action) || isScene(action);
const reported = { source: ["own", "touch", "hub"], rest: ["awake", "resting", "asleep"],
    move: ["none", "look", "pet", "drowsy", "nod", "shake", "turn", "center", "steer"], feeling: ["pleased", "enough", "annoyed", "offended"] };
const expressionResults = new Set(["awaitingAck", "applied", "rejected", "expired", "duplicate", "canceled"]);

export function loadOperator(path) {
    if (!path) return null;
    try {
        if (!isAbsolute(path) || !statSync(path).isFile() || statSync(path).size > 4096) throw new Error();
        const data = JSON.parse(readFileSync(path, "utf8"));
        if (typeof data.operatorToken !== "string" || !/^[a-f0-9]{64}$/.test(data.operatorToken)) throw new Error();
        return data.operatorToken;
    } catch {
        throw new Error("Physical Studio private operator configuration is invalid.");
    }
}

// Numeric loopback, same-origin browser, non-simple custom header.
// All preflights and cross-origin requests fail before a private file or the USB port is used.
export function isStudioRequest(req, reading) {
    const h = req.headers;
    return req.socket.remoteAddress === "127.0.0.1" && req.socket.localAddress === "127.0.0.1" &&
        h.host === "127.0.0.1:5173" && h["sec-fetch-site"] === "same-origin" && h["x-companion-studio"] === "1" &&
        (h.origin === origin || (reading && h.origin === undefined));
}

// A fresh server-to-server request, never a generic proxy. Browser-provided
// headers, cookies, URL fragments and credentials are not forwarded.
export function requestOperator(token, action, session) {
    return new Promise((resolve, reject) => {
        if (!isAction(action)) { reject(new Error("Invalid operator action")); return; }
        const upstream = request({
            hostname: "127.0.0.1", port: 5080, path: `/device/operator/${reads.get(action) ?? action}`,
            method: reads.has(action) ? "GET" : "POST", agent: false,
            headers: {
                Authorization: `Bearer ${token}`,
                Accept: "application/json",
                ...(session ? { "X-Companion-Session": session, "Content-Length": "0" } : {}),
            },
        }, (response) => {
            const chunks = [];
            let length = 0;
            response.on("data", (chunk) => {
                length += chunk.length;
                if (length > 4096) upstream.destroy(new Error("Operator response too large"));
                else chunks.push(chunk);
            });
            response.on("error", reject);
            response.on("end", () => {
                try {
                    const body = JSON.parse(Buffer.concat(chunks).toString("utf8"));
                    resolve({ status: response.statusCode, body });
                } catch { reject(new Error("Invalid operator response")); }
            });
        });
        const deadline = setTimeout(() => upstream.destroy(new Error("Operator deadline")), 2000);
        upstream.on("error", reject);
        upstream.on("close", () => clearTimeout(deadline));
        upstream.end();
    });
}

// The robot's own report, or null while it has not reported.
function projectRobot(robot) {
    if (robot === null) return null;
    const { pose, source, talking, rest, move, feeling, pets } = robot;
    if (!poses.includes(pose) || !reported.source.includes(source) || typeof talking !== "boolean" ||
        !reported.rest.includes(rest) || !reported.move.includes(move) || !reported.feeling.includes(feeling) ||
        !Number.isInteger(pets) || pets < 0) throw new Error("Invalid robot report");
    return { pose, source, talking, rest, move, feeling, pets };
}

function reply(res, status, body) {
    if (res.destroyed || res.writableEnded) return;
    res.writeHead(status, {
        "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store",
        "X-Content-Type-Options": "nosniff",
    });
    res.end(JSON.stringify(body));
}

function replyPhoto(res, photo) {
    if (res.destroyed || res.writableEnded) return;
    res.writeHead(200, {
        "Content-Type": "image/bmp", "Content-Length": photo.bytes.length, "Cache-Control": "no-store",
        "X-Content-Type-Options": "nosniff", "X-Companion-Snapshot": photo.id,
    });
    res.end(photo.bytes);
}

export function createPhysicalMiddleware(token, call = requestOperator, view = requestSnapshot, watch = requestFrame) {
    let pending = null;
    let stopping = false;
    let dressing = false;
    let stops = 0;
    let viewing = false;
    let watching = false;
    // A photo that was on its way when Stop arrived is dropped, not shown.
    async function sendPhoto(res, session) {
        if (stopping || viewing) { reply(res, 409, { accepted: false }); return; }
        const before = stops;
        viewing = true;
        let photo = null;
        try { photo = await view(token, session); } catch { /* Same as below: no upstream details. */ }
        finally { viewing = false; }
        if (stops !== before || photo?.status === 409) reply(res, 409, { accepted: false });
        else if (photo?.status === 404) reply(res, 404, { error: "no_photo" });
        else if (isSnapshot(photo)) replyPhoto(res, photo);
        else reply(res, 502, { error: "gateway_unavailable" });
    }
    // Live pictures never wait for or hold up a command.
    async function sendFrame(res, session, after) {
        if (stopping || watching) { reply(res, 409, { accepted: false }); return; }
        const before = stops;
        watching = true;
        let frame = null;
        try { frame = await watch(token, session, after); } catch { /* No upstream details. */ }
        finally { watching = false; }
        if (stops !== before) reply(res, 409, { accepted: false });
        else if (frame?.status === 409) reply(res, 410, { error: "no_view" });
        else if (frame?.status === 204) { if (!res.destroyed) { res.writeHead(204, { "Cache-Control": "no-store" }); res.end(); } }
        else if (isFrame(frame)) {
            if (res.destroyed || res.writableEnded) return;
            res.writeHead(200, {
                "Content-Type": "image/jpeg", "Content-Length": frame.bytes.length, "Cache-Control": "no-store",
                "X-Content-Type-Options": "nosniff", "X-Companion-Frame": frame.number,
            });
            res.end(frame.bytes);
        } else reply(res, 502, { error: "gateway_unavailable" });
    }
    async function forward(action, session) {
        try {
            const result = await call(token, action, session);
            if (action === "status" && result.status === 200) {
                const s = result.body.status;
                const lcdReactionsApplied = result.body.lcdReactionsApplied;
                if (!s || !Number.isSafeInteger(lcdReactionsApplied) || lcdReactionsApplied < 0 ||
                    lcdReactionsApplied > s.touchCount) throw new Error("Invalid physical status");
                const { expressionsSupported, expressionReady, lastExpression, dialogExpressions, sceneSupported, stickSupported } = result.body;
                if (typeof expressionsSupported !== "boolean" || typeof expressionReady !== "boolean" ||
                    typeof dialogExpressions !== "boolean" || typeof sceneSupported !== "boolean" ||
                    typeof stickSupported !== "boolean" || (stickSupported && !sceneSupported) ||
                    (!s.connected && sceneSupported) || (dialogExpressions && !s.connected) ||
                    (!s.connected && expressionsSupported) ||
                    (!expressionsSupported && (expressionReady || lastExpression !== null)) ||
                    (expressionReady && (!s.connected || !s.armed || lastExpression?.result === "awaitingAck")) ||
                    (lastExpression !== null && (!lastExpression || !poses.includes(lastExpression.pose) ||
                        !expressionResults.has(lastExpression.result)))) throw new Error("Invalid expression status");
                // Project the known status fields only; never relay arbitrary upstream content.
                return { status: 200, body: {
                    connected: s.connected, sessionId: s.sessionId, armed: s.armed, muted: s.muted,
                    touchCount: s.touchCount, lcdReactionsApplied, freeHeap: s.freeHeap, freePsram: s.freePsram,
                    lastDisplayAck: s.lastDisplayAck,
                    expressionsSupported, expressionReady, dialogExpressions, sceneSupported, stickSupported, robot: projectRobot(result.body.robot),
                    lastExpression: lastExpression === null ? null : { pose: lastExpression.pose, result: lastExpression.result },
                } };
            }
            if (action === "capabilities") {
                if (result.status !== 200) throw new Error("Invalid capability status");
                return { status: 200, body: projectCapabilities(result.body) };
            }
            if (capabilityRequests.has(action)) {
                const receipt = projectReceipt(result.status, result.body);
                if (!receipt) throw new Error("Invalid capability receipt");
                return { status: result.status, body: receipt };
            }
            if (action !== "status" && (result.status === 202 || result.status === 409) &&
                result.body?.accepted === (result.status === 202)) {
                return { status: result.status, body: { accepted: result.body.accepted } };
            }
            if (action !== "status" && result.status === 409) return { status: 409, body: { accepted: false } };
        } catch { /* Do not log or return credentials, URLs or upstream content. */ }
        return { status: 502, body: { error: "gateway_unavailable" } };
    }
    return async (req, res, next) => {
        if (!req.url?.startsWith(prefix)) { next(); return; }
        const action = req.url.slice(prefix.length);
        const photo = action === snapshotPath, frame = action === framePath;
        const reading = photo || frame || reads.has(action);
        if (!photo && !frame && !isAction(action)) { reply(res, 404, { error: "not_found" }); return; }
        const h = req.headers;
        if (!isStudioRequest(req, reading)) { reply(res, 403, { error: "forbidden" }); return; }
        if (req.method !== (reading ? "GET" : "POST") ||
            h["transfer-encoding"] !== undefined || (h["content-length"] !== undefined && h["content-length"] !== "0")) {
            reply(res, 400, { error: "invalid_request" }); return;
        }
        const session = h["x-companion-session"];
        if (!reads.has(action) && (typeof session !== "string" || !uuid.test(session) || session === "00000000-0000-0000-0000-000000000000")) {
            reply(res, 400, { error: "invalid_session" }); return;
        }
        if (!token) { reply(res, 503, { error: "physical_disabled" }); return; }
        if (photo) { await sendPhoto(res, session); return; }
        if (frame) {
            const after = h["x-companion-frame"] ?? "0";
            if (!frameNumber.test(after)) { reply(res, 400, { error: "invalid_request" }); return; }
            await sendFrame(res, session, after); return;
        }
        if (reading) {
            const result = await forward(action, undefined); reply(res, result.status, result.body); return;
        }
        if (isScene(action)) {
            if (stopping || dressing) { reply(res, 409, { accepted: false }); return; }
            dressing = true;
            try { const result = await forward(action, session); reply(res, result.status, result.body); }
            finally { dressing = false; }
            return;
        }
        // One operation in flight, plus a single priority Stop. Never queue arm
        // greet or expression; Stop follows an already dispatched operation, not vice versa.
        if (stopping || (pending && action !== "stop")) { reply(res, 409, { accepted: false }); return; }
        if (action === "stop") {
            stopping = true;
            stops++;
            try {
                if (pending) await pending;
                const result = await forward(action, session); reply(res, result.status, result.body);
            } finally { stopping = false; }
            return;
        }
        const operation = forward(action, session);
        pending = operation;
        try {
            const result = await operation; reply(res, result.status, result.body);
        } finally { pending = null; }
    };
}

export function physicalDevicePlugin() {
    return {
        name: "companion-physical-operator",
        configureServer(server) {
            const token = loadOperator(process.env.COMPANION_STUDIO_OPERATOR_CONFIG);
            server.middlewares.use(createPhysicalMiddleware(token));
        },
    };
}
