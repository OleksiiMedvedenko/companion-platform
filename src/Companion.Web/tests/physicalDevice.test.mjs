import { test } from "node:test";
import assert from "node:assert/strict";
import { createServer, request } from "node:http";
import { mkdtempSync, writeFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { createPhysicalMiddleware, loadOperator } from "../server/physicalDevice.mjs";
import { isDeviceStatus, isPhysicalAction, maySubmit } from "../src/contracts/physicalDevice.ts";
import { PhysicalSession } from "../src/features/device/physicalSession.ts";
import { expressions } from "../src/features/face/faceModel.ts";
import { physicalMessages } from "../src/localization/physicalMessages.ts";

const token = "a".repeat(64);
const first = "11111111-2222-4333-8444-555555555555";
const second = "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee";
const status = { connected: true, sessionId: first, armed: false, muted: true, touchCount: 0, lcdReactionsApplied: 0,
    freeHeap: 150000, freePsram: 8200000, lastDisplayAck: null,
    expressionsSupported: false, expressionReady: false, lastExpression: null, dialogExpressions: false, sceneSupported: false, stickSupported: false, robot: null };
const { lcdReactionsApplied, expressionsSupported, expressionReady, lastExpression, dialogExpressions, sceneSupported, stickSupported, robot, ...gatewayStatus } = status;
test("dialogue expressions require an armed, unmuted supported session", () => {
    const active = { ...status, armed: true, muted: false, expressionsSupported: true, expressionReady: true };
    assert.equal(isPhysicalAction("dialog-on"), true);
    assert.equal(maySubmit(status, null, "dialog-on"), false);
    assert.equal(maySubmit({ ...active, muted: true }, null, "dialog-on"), false);
    assert.equal(maySubmit(active, null, "dialog-on"), true);
    assert.equal(maySubmit(active, null, "dialog-off"), true);
    assert.equal(maySubmit(null, null, "dialog-on"), false);
});
const physicalWire = { status: gatewayStatus, lcdReactionsApplied, expressionsSupported, expressionReady, lastExpression, dialogExpressions, sceneSupported, stickSupported, robot };
const browser = { Host: "127.0.0.1:5173", "Sec-Fetch-Site": "same-origin", "X-Companion-Studio": "1" };
const mutation = { ...browser, Origin: "http://127.0.0.1:5173", "X-Companion-Session": first, "Content-Length": "0" };
const tick = () => new Promise((resolve) => setImmediate(resolve));
function deferred() { let resolve; const promise = new Promise((done) => { resolve = done; }); return { promise, resolve }; }

async function serverFixture(t, middleware) {
    const server = createServer((req, res) => void middleware(req, res, () => { res.writeHead(404); res.end(); }));
    await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
    t.after(() => new Promise((resolve) => server.close(resolve)));
    const port = server.address().port;
    return (path, method, headers, body) => new Promise((resolve, reject) => {
        const req = request({ host: "127.0.0.1", port, path, method, headers, agent: false }, (res) => {
            let data = "";
            res.setEncoding("utf8"); res.on("data", (part) => { data += part; });
            res.on("end", () => resolve({ code: res.statusCode, data: data ? JSON.parse(data) : null, headers: res.headers }));
        });
        req.on("error", reject); req.end(body);
    });
}

test("physical status rejects malformed or unsafe shapes and guards controls", () => {
    assert.equal(isDeviceStatus(status), true);
    for (const invalid of [{ ...status, sessionId: null }, { ...status, touchCount: -1 }, { ...status, touchCount: 257 }, { ...status, lcdReactionsApplied: 1 }, { ...status, lcdReactionsApplied: -1 }, gatewayStatus,
        { ...status, lastDisplayAck: "anything" }, { ...status, token }, { ...status, freeHeap: Infinity }, { ...status, connected: false, armed: true }]) {
        assert.equal(isDeviceStatus(invalid), false);
    }
    assert.equal(maySubmit(status, null, "arm"), true);
    assert.equal(maySubmit(status, null, "greet"), false);
    assert.equal(maySubmit({ ...status, armed: true, muted: false }, null, "greet"), true);
    assert.equal(maySubmit(status, "arm", "stop"), true);
    assert.equal(maySubmit(status, "stop", "arm"), false);
    assert.equal(maySubmit(null, null, "stop"), false);
    assert.equal(maySubmit({ ...status, freeHeap: null }, null, "arm"), false);
});

test("expression controls require negotiated support, arm and a free display slot", () => {
    const active = { ...status, armed: true, expressionsSupported: true, expressionReady: true };
    for (const pose of expressions) {
        const action = `expression/${pose}`;
        assert.equal(isPhysicalAction(action), true);
        assert.equal(maySubmit(status, null, action), false);
        assert.equal(maySubmit({ ...active, expressionReady: false }, null, action), false);
        assert.equal(maySubmit(active, null, action), true);
        assert.equal(maySubmit(active, "greet", action), false);
    }
    assert.equal(isPhysicalAction("expression/../stop"), false);
    assert.equal(isDeviceStatus(active), true);
    for (const invalid of [{ ...status, expressionReady: true },
        { ...active, armed: false }, { ...active, lastExpression: { pose: "happy", result: "awaitingAck" } }, { ...active, lastExpression: { pose: "motor", result: "applied" } },
        { ...active, lastExpression: { pose: "happy", result: "unknown" } },
        { ...status, lastExpression: { pose: "happy", result: "applied" } }]) {
        assert.equal(isDeviceStatus(invalid), false);
    }
    assert.equal(isDeviceStatus({ ...active, expressionReady: false, lastExpression: { pose: "shy", result: "awaitingAck" } }), true);
});

test("private operator configuration is opt-in and invalid secrets are not printed", () => {
    assert.equal(loadOperator(undefined), null);
    const folder = mkdtempSync(join(tmpdir(), "companion-bridge-"));
    try {
        const path = join(folder, "operator.json");
        writeFileSync(path, JSON.stringify({ operatorToken: token }));
        assert.equal(loadOperator(path), token);
        writeFileSync(path, JSON.stringify({ operatorToken: "not-a-token" }));
        assert.throws(() => loadOperator(path), /^Error: Physical Studio private operator configuration is invalid\.$/);
    } finally { rmSync(folder, { recursive: true, force: true }); }
});

test("real local middleware denies cross-origin, wrong Host, invalid methods, body, query and missing session", async (t) => {
    const seen = [];
    const send = await serverFixture(t, createPhysicalMiddleware(token, async (...args) => { seen.push(args); return { status: 200, body: physicalWire }; }));
    const root = "/api/physical-device/";
    const cases = [
        ["status", "GET", { ...browser, Host: "attacker.example" }, 403],
        ["status", "GET", { ...browser, "Sec-Fetch-Site": "cross-site" }, 403],
        ["status", "GET", { ...browser, Origin: "http://evil.example" }, 403],
        ["status", "GET", { Host: browser.Host }, 403],
        ["arm", "POST", { ...mutation, Origin: "http://127.0.0.1:4173" }, 403],
        ["arm", "OPTIONS", mutation, 400],
        ["arm", "GET", mutation, 400],
        ["arm", "POST", { ...mutation, "X-Companion-Session": "invalid" }, 400],
        ["arm", "POST", { ...mutation, "X-Companion-Session": undefined }, 400],
        ["arm?x=1", "POST", mutation, 404], ["arbitrary", "POST", mutation, 404],
    ];
    for (const [path, method, input, expected] of cases) {
        const headers = Object.fromEntries(Object.entries(input).filter(([, value]) => value !== undefined));
        const reply = await send(root + path, method, headers);
        assert.equal(reply.code, expected, path); assert.equal(reply.headers["access-control-allow-origin"], undefined);
    }
    assert.equal((await send(root + "greet", "POST", { ...mutation, "Content-Length": "1" }, "x")).code, 400);
    assert.deepEqual(seen, []);
});

test("bridge disabled by default, forwards only allowlisted fields and exact session", async (t) => {
    const disabled = await serverFixture(t, createPhysicalMiddleware(null, () => { assert.fail("must not call"); }));
    assert.equal((await disabled("/api/physical-device/status", "GET", browser)).code, 503);
    const calls = [];
    const send = await serverFixture(t, createPhysicalMiddleware(token, async (credential, action, session) => {
        calls.push([credential, action, session]);
        return action === "status" ? { status: 200, body: { ...physicalWire, status: { ...gatewayStatus, secret: token }, secret: token } } : { status: 202, body: { accepted: true } };
    }));
    const result = await send("/api/physical-device/status", "GET", browser);
    assert.deepEqual(result.data, status); assert.equal(result.headers["cache-control"], "no-store");
    assert.deepEqual((await send("/api/physical-device/arm", "POST", mutation)).data, { accepted: true });
    assert.deepEqual(calls, [[token, "status", undefined], [token, "arm", first]]);
});

test("extended physical status distinguishes applied LCD reactions from taps and refuses legacy upstream", async (t) => {
    let wire = { ...physicalWire, status: { ...gatewayStatus, touchCount: 2, lastDisplayAck: "applied" }, lcdReactionsApplied: 1 };
    const send = await serverFixture(t, createPhysicalMiddleware(token, async () => ({ status: 200, body: wire })));
    const path = "/api/physical-device/status";
    const result = await send(path, "GET", browser);
    assert.equal(result.code, 200);
    assert.equal(isDeviceStatus(result.data), true);
    assert.equal(result.data.touchCount, 2);
    assert.equal(result.data.lcdReactionsApplied, 1);
    wire = gatewayStatus;
    assert.equal((await send(path, "GET", browser)).code, 502);
});

test("bridge only forwards explicit allowlisted expressions with observed session and projects expression ACK", async (t) => {
    const calls = [];
    const wire = { ...physicalWire, expressionsSupported: true,
        lastExpression: { pose: "shy", result: "applied", secret: token } };
    const send = await serverFixture(t, createPhysicalMiddleware(token, async (_, action, session) => {
        if (action === "status") return { status: 200, body: wire };
        calls.push([action, session]); return { status: 202, body: { accepted: true } };
    }));
    const root = "/api/physical-device/";
    for (const pose of expressions) assert.equal((await send(root + `expression/${pose}`, "POST", mutation)).code, 202);
    for (const invalid of ["expression/motor", "expression/Happy", "expression/happy?x=1", "expression/../arm"]) {
        assert.equal((await send(root + invalid, "POST", mutation)).code, 404);
    }
    const withoutSession = { ...mutation };
    delete withoutSession["X-Companion-Session"];
    assert.equal((await send(root + "expression/happy", "POST", withoutSession)).code, 400);
    assert.deepEqual(calls, expressions.map((pose) => [`expression/${pose}`, first]));
    const result = await send(root + "status", "GET", browser);
    assert.deepEqual(result.data.lastExpression, { pose: "shy", result: "applied" });
});

test("Stop follows one in-flight request and rejects queued arm/greet", async (t) => {
    const arm = deferred(); const reached = deferred(); const calls = [];
    const send = await serverFixture(t, createPhysicalMiddleware(token, async (_, action) => {
        calls.push(action);
        if (action === "arm") { reached.resolve(); await arm.promise; }
        return { status: 202, body: { accepted: true } };
    }));
    const a = send("/api/physical-device/arm", "POST", mutation); await reached.promise;
    const rejected = await send("/api/physical-device/greet", "POST", mutation);
    assert.equal(rejected.code, 409);
    const stop = send("/api/physical-device/stop", "POST", mutation);
    arm.resolve();
    assert.equal((await a).code, 202); assert.equal((await stop).code, 202);
    assert.deepEqual(calls, ["arm", "stop"]);
});

test("session only accepts explicit actions and ignores a late receipt after visibility change", async () => {
    let state; let observed = status; const send = deferred(); const calls = [];
    const session = new PhysicalSession({ read: async () => observed, send: async (...args) => { calls.push(args.slice(0, 2)); return send.promise; } }, (s) => { state = s; });
    try {
        session.setVisible(true); await tick();
        assert.equal(state.status.sessionId, first); assert.deepEqual(calls, []);
        const action = session.submit("arm");
        assert.equal(state.pending, "arm");
        await session.submit("greet"); assert.deepEqual(calls, [["arm", first]]);
        session.setVisible(false); observed = { ...status, sessionId: second };
        session.setVisible(true); await tick(); send.resolve(true); await action;
        assert.equal(state.status.sessionId, second); assert.equal(state.receipt, null);
        assert.deepEqual(calls, [["arm", first]]);
    } finally { session.dispose(); }
});

test("Stop supersedes a pending browser receipt, fresh status controls subsequent actions", async () => {
    let state; const arm = deferred(); const stop = deferred(); const calls = [];
    const session = new PhysicalSession({ read: async () => status, send: (action, id) => { calls.push([action, id]); return action === "arm" ? arm.promise : stop.promise; } }, (s) => { state = s; });
    try {
        session.setVisible(true); await tick();
        const a = session.submit("arm"); const s = session.submit("stop");
        assert.equal(state.pending, "stop");
        arm.resolve(true); await a; assert.equal(state.pending, "stop");
        stop.resolve(true); await s; await tick();
        assert.equal(state.receipt.action, "stop"); assert.equal(state.receipt.result, "accepted");
        assert.deepEqual(calls, [["arm", first], ["stop", first]]);
    } finally { session.dispose(); }
});

test("physical locale catalogs are complete", () => {
    const keys = Object.keys(physicalMessages["en-US"]).sort();
    for (const lang of Object.values(physicalMessages)) assert.deepEqual(Object.keys(lang).sort(), keys);
});

test("browser API uses same-origin routes, exact session and never embeds a bearer credential", async (t) => {
    const { getDeviceStatus, sendDeviceAction } = await import("../src/services/physicalDeviceApi.ts");
    const called = [];
    t.mock.method(globalThis, "fetch", async (path, options) => {
        called.push([path, options]);
        return path.endsWith("status") ? Response.json(status) : Response.json({ accepted: true }, { status: 202 });
    });
    const signal = new AbortController().signal;
    assert.deepEqual(await getDeviceStatus(signal), status);
    assert.equal(await sendDeviceAction("greet", first, signal), true);
    assert.equal(called[0][0], "/api/physical-device/status");
    assert.equal(called[1][0], "/api/physical-device/greet");
    assert.equal(called[1][1].headers["X-Companion-Session"], first);
    assert.equal(called[1][1].headers.Authorization, undefined);
    assert.equal(called[1][1].redirect, "error");
    await assert.rejects(sendDeviceAction("arm", "invalid", signal));
    await assert.rejects(sendDeviceAction("expression/../stop", first, signal));
    assert.equal(called.length, 2);
});

test("browser API never treats HTTP acceptance as a display ACK and rejects mismatched receipts", async (t) => {
    const { sendDeviceAction } = await import("../src/services/physicalDeviceApi.ts");
    t.mock.method(globalThis, "fetch", async () => Response.json({ accepted: false }, { status: 202 }));
    await assert.rejects(sendDeviceAction("arm", first, new AbortController().signal));
});

test("Stop preempts an in-flight browser expression and drops the stale receipt", async () => {
    let state; const expression = deferred(); const stop = deferred(); const calls = [];
    const active = { ...status, armed: true, expressionsSupported: true, expressionReady: true };
    const session = new PhysicalSession({ read: async () => active, send: (action, id) => {
        calls.push([action, id]); return action === "stop" ? stop.promise : expression.promise;
    } }, (s) => { state = s; });
    try {
        session.setVisible(true); await tick();
        const a = session.submit("expression/happy");
        await session.submit("expression/sad");
        const b = session.submit("stop");
        expression.resolve(true); await a;
        assert.equal(state.pending, "stop");
        stop.resolve(true); await b;
        assert.equal(state.receipt.action, "stop");
        assert.deepEqual(calls, [["expression/happy", first], ["stop", first]]);
    } finally { session.dispose(); }
});

test("one switch activates the robot, then enables the conversation faces, each once", async (t) => {
    t.mock.timers.enable({ apis: ["setTimeout", "Date"] });
    let state; const calls = []; const active = { ...status, armed: true, muted: false, expressionsSupported: true, expressionReady: true };
    let observed = { ...status, expressionsSupported: true };
    const session = new PhysicalSession({ read: async () => observed, send: async (action) => { calls.push(action); return true; } }, (s) => { state = s; });
    const poll = async (next) => { observed = next; t.mock.timers.tick(900); await tick(); await tick(); };
    try {
        session.setVisible(true); await tick();
        session.showFaces(true); await tick();
        assert.deepEqual(calls, ["arm"]); assert.equal(state.facesWanted, true);
        await poll({ ...active, expressionReady: false }); assert.deepEqual(calls, ["arm"]);
        await poll(active); await poll(active); assert.deepEqual(calls, ["arm", "dialog-on"]);
        await poll({ ...active, dialogExpressions: true });
        assert.equal(state.facesWanted, false); assert.equal(state.facesFailed, false);
        session.showFaces(false); await tick(); assert.deepEqual(calls, ["arm", "dialog-on", "dialog-off"]);
    } finally { session.dispose(); }
});

test("Stop, an unknown result, a new session or the deadline end the switch without a retry", async (t) => {
    t.mock.timers.enable({ apis: ["setTimeout", "Date"] });
    const idle = { ...status, expressionsSupported: true }, active = { ...idle, armed: true, muted: false, expressionReady: true };
    for (const [end, failed] of [["cancel", false], ["unknown", true], ["session", true], ["deadline", true]]) {
        let state, observed = idle; const calls = [];
        const session = new PhysicalSession({ read: async () => observed, send: async (action) => { calls.push(action); if (end === "unknown") throw new Error(); return true; } }, (s) => { state = s; });
        const poll = async (next, ms = 900) => { observed = next; t.mock.timers.tick(ms); await tick(); await tick(); };
        session.setVisible(true); await tick();
        session.showFaces(true); await tick();
        if (end === "cancel") session.cancelFaces();
        if (end === "deadline") for (let i = 0; i < 15; i++) await poll(idle);
        await poll(end === "session" ? { ...active, sessionId: second } : active); await poll(active);
        assert.deepEqual(calls, ["arm"], end); assert.equal(state.facesWanted, false, end); assert.equal(state.facesFailed, failed, end);
        session.dispose();
    }
});

test("a refusal is asked again at most twice, and never after Stop", async (t) => {
    t.mock.timers.enable({ apis: ["setTimeout", "Date"] });
    const idle = { ...status, expressionsSupported: true }, active = { ...idle, armed: true, muted: false, expressionReady: true };
    for (const [refusals, stop, expected, failed] of [
        [1, false, ["arm", "arm", "dialog-on"], false], [9, false, ["arm", "arm", "arm"], true], [9, true, ["arm"], false]]) {
        let state, left = refusals, armed = false; const calls = [];
        const session = new PhysicalSession({ read: async () => armed ? active : idle, send: async (action) => {
            calls.push(action);
            if (left-- > 0) return false;
            armed = true; return true;
        } }, (s) => { state = s; });
        session.setVisible(true); await tick();
        session.showFaces(true); await tick();
        if (stop) session.cancelFaces();
        for (let i = 0; i < 8; i++) { t.mock.timers.tick(900); await tick(); await tick(); }
        assert.deepEqual(calls, expected); assert.equal(state.facesFailed, failed);
        session.dispose();
    }
});
