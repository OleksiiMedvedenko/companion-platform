import { test } from "node:test";
import assert from "node:assert/strict";
import { createServer, request } from "node:http";
import { createPhysicalMiddleware, requestOperator } from "../server/physicalDevice.mjs";
import { isCapabilityRequest, isCapabilityStatus } from "../src/contracts/capabilities.ts";

const token = "a".repeat(64);
const session = "11111111-2222-4333-8444-555555555555";
const id = "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee";
const root = "/api/physical-device/";
const browser = { Host: "127.0.0.1:5173", "Sec-Fetch-Site": "same-origin", "X-Companion-Studio": "1" };
const bound = { ...browser, "X-Companion-Session": session };
const mutation = { ...bound, Origin: "http://127.0.0.1:5173", "Content-Length": "0" };
const wire = () => ({
    simulated: true, connected: true, sessionId: session, supported: true, armed: true, stop: "none",
    capabilities: ["headTouch", "camera", "motion", "idleMotion", "speaker", "microphone"].map((name, index) => ({
        name, advertised: index < 2, implemented: index < 2, state: index === 1 ? "on" : "off", secondsLeft: index === 1 ? 42 : null,
        busy: false, fault: null, lastResult: index === 1 ? { id, action: "enable", result: "applied", reason: null } : null })),
    headTouch: { count: 1, lastZone: 2, lastHeldMs: 180 },
    camera: { mediaConnected: true, snapshotId: null, snapshotSecondsLeft: null, view: "off", viewReason: null },
});
function photo() {
    const bytes = Buffer.alloc(230454);
    bytes.write("BM"); bytes.writeUInt32LE(230454, 2); bytes.writeUInt32LE(54, 10);
    bytes.writeInt32LE(320, 18); bytes.writeInt32LE(240, 22); bytes.writeUInt16LE(24, 28);
    return { status: 200, type: "image/bmp", id, bytes };
}

async function fixture(t, call, view, watch) {
    const middleware = createPhysicalMiddleware(token, call, view, watch);
    const server = createServer((req, res) => void middleware(req, res, () => { res.writeHead(404); res.end(); }));
    await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
    t.after(() => new Promise((resolve) => server.close(resolve)));
    return (path, method, headers) => new Promise((resolve, reject) => {
        const req = request({ host: "127.0.0.1", port: server.address().port, path: root + path, method, headers, agent: false }, (res) => {
            const chunks = [];
            res.on("data", (part) => chunks.push(part));
            res.on("end", () => { const bytes = Buffer.concat(chunks);
                resolve({ code: res.statusCode, headers: res.headers, bytes, json: () => JSON.parse(bytes.toString()) }); });
        });
        req.on("error", reject); req.end();
    });
}

test("capability overview is projected and strictly validated", async (t) => {
    let body = { ...wire(), secret: token };
    body.camera.secret = token; body.capabilities[1].lastResult.secret = token;
    const send = await fixture(t, async () => ({ status: 200, body }));
    const good = await send("capabilities", "GET", browser);
    assert.equal(good.code, 200); assert.equal(good.headers["cache-control"], "no-store");
    assert.deepEqual(good.json(), wire()); assert.equal(isCapabilityStatus(good.json()), true);
    const broken = [
        (s) => { delete s.simulated; }, (s) => { s.simulated = "true"; }, (s) => { s.sessionId = "x"; }, (s) => { s.connected = false; },
        (s) => { delete s.stop; }, (s) => { s.stop = true; }, (s) => { s.stop = "done"; },
        (s) => { s.capabilities.pop(); }, (s) => { s.capabilities[0].state = "active"; }, (s) => { s.capabilities[1].secondsLeft = null; },
        (s) => { s.capabilities[1].fault = "<b>"; }, (s) => { s.capabilities[1].lastResult.reason = "free text"; },
        (s) => { s.headTouch.lastZone = 4; }, (s) => { s.camera.snapshotId = id; }, (s) => { s.camera = null; },
        (s) => { s.camera.view = "live"; }, (s) => { delete s.camera.view; }, (s) => { s.camera.viewReason = "free text"; },
    ];
    for (const change of broken) {
        body = wire(); change(body);
        assert.equal((await send("capabilities", "GET", browser)).code, 502, String(change));
    }
});

test("only the exact capability operations are forwarded, with the observed session", async (t) => {
    const calls = [];
    const send = await fixture(t, async (_, action, id_) => { calls.push([action, id_]); return { status: 202, body: { accepted: true, reason: null, requestId: id } }; },
        () => assert.fail("no photo request expected"));
    const allowed = ["headTouch", "camera", "motion", "idleMotion"].flatMap((name) => ["enable", "disable", "recover"].map((verb) => `capability/${name}/${verb}`))
        .concat("camera/capture", "camera/view/start", "camera/view/stop", "motion/nod", "motion/shake", "motion/left", "motion/right", "motion/center");
    for (const action of allowed) {
        assert.equal(isCapabilityRequest(action), true);
        const reply = await send(action, "POST", mutation);
        assert.equal(reply.code, 202); assert.deepEqual(reply.json(), { accepted: true, reason: null, requestId: id });
    }
    assert.deepEqual(calls.splice(0), allowed.map((action) => [action, session]));
    for (const action of ["motion/up", "motion/nod/fast", "capability/speaker/enable", "capability/microphone/enable", "capability/camera/Enable",
        "capability/camera/enable/", "capability/camera", "camera/capture?x=1", "camera/snapshot?x=1", "camera/../arm"]) {
        assert.equal((await send(action, "POST", mutation)).code, 404, action);
        assert.equal(isCapabilityRequest(action), false);
    }
    const refused = [
        ["camera/capture", "GET", mutation, 400], ["camera/capture", "POST", { ...mutation, Origin: "http://evil.example" }, 403],
        ["camera/capture", "POST", bound, 403], ["camera/capture", "POST", { ...mutation, "X-Companion-Session": "x" }, 400],
        ["camera/snapshot", "POST", mutation, 400], ["camera/snapshot", "GET", browser, 400],
        ["camera/snapshot", "GET", { ...bound, "Sec-Fetch-Site": "cross-site" }, 403], ["camera/snapshot", "GET", { ...bound, Host: "evil.example" }, 403],
        ["capabilities", "POST", mutation, 400], ["capabilities", "GET", { Host: browser.Host }, 403],
    ];
    for (const [path, method, headers, code] of refused) assert.equal((await send(path, method, headers)).code, code, `${method} ${path}`);
    assert.deepEqual(calls, []);
    await assert.rejects(requestOperator(token, "camera/snapshot", session));
});

test("refusals keep only a known reason", async (t) => {
    let result = { status: 409, body: { accepted: false, reason: "busy", requestId: null, secret: token } };
    const send = await fixture(t, async () => result);
    assert.deepEqual((await send("camera/capture", "POST", mutation)).json(), { accepted: false, reason: "busy", requestId: null });
    for (const body of [{ accepted: false, reason: token, requestId: null }, { accepted: true, reason: null, requestId: id }, { accepted: false }]) {
        result = { status: 409, body };
        assert.equal((await send("camera/capture", "POST", mutation)).code, 502);
    }
    result = { status: 202, body: { accepted: true, reason: null, requestId: null } };
    assert.equal((await send("camera/capture", "POST", mutation)).code, 502);
});

test("photo route passes one exact image and nothing else", async (t) => {
    let result = photo();
    const send = await fixture(t, () => assert.fail("no JSON request expected"), async (credential, id_) => {
        assert.equal(credential, token); assert.equal(id_, session); return result;
    });
    const good = await send("camera/snapshot", "GET", bound);
    assert.equal(good.code, 200); assert.equal(good.headers["content-type"], "image/bmp"); assert.equal(good.headers["cache-control"], "no-store");
    assert.equal(good.headers["x-content-type-options"], "nosniff"); assert.equal(good.headers["x-companion-snapshot"], id);
    assert.deepEqual(good.bytes, photo().bytes);
    const png = photo(); png.bytes.write("PN");
    for (const [bad, code] of [[{ ...photo(), type: "text/html" }, 502], [{ ...photo(), id: "x" }, 502], [{ ...photo(), bytes: photo().bytes.subarray(1) }, 502],
        [png, 502], [{ status: 401 }, 502], [{ status: 404 }, 404], [{ status: 409 }, 409]]) {
        result = bad;
        assert.equal((await send("camera/snapshot", "GET", bound)).code, code);
    }
});

test("Stop is not delayed by a photo download and the photo is dropped", async (t) => {
    let finish; const started = Promise.withResolvers();
    const send = await fixture(t, async () => ({ status: 202, body: { accepted: true } }),
        () => { started.resolve(); return new Promise((resolve) => { finish = () => resolve(photo()); }); });
    const download = send("camera/snapshot", "GET", bound); await started.promise;
    assert.equal((await send("camera/snapshot", "GET", bound)).code, 409);
    assert.equal((await send("stop", "POST", mutation)).code, 202);
    finish();
    const dropped = await download;
    assert.equal(dropped.code, 409); assert.deepEqual(dropped.json(), { accepted: false });
});

test("live pictures pass one at a time, beside commands, and Stop drops them", async (t) => {
    const jpeg = Buffer.from([0xff, 0xd8, 1, 2, 3, 0xff, 0xd9]);
    const good = () => ({ status: 200, type: "image/jpeg", number: "7", bytes: jpeg });
    let result = good();
    const asked = [];
    let gate = null;
    const send = await fixture(t, async () => ({ status: 202, body: { accepted: true, reason: null, requestId: id } }), () => assert.fail("no photo"),
        async (credential, session_, after) => { assert.equal(credential, token); asked.push([session_, after]); if (gate) await gate.promise; return result; });
    const first = await send("camera/frame", "GET", { ...bound, "X-Companion-Frame": "6" });
    assert.equal(first.code, 200); assert.deepEqual(first.bytes, jpeg);
    assert.equal(first.headers["content-type"], "image/jpeg"); assert.equal(first.headers["cache-control"], "no-store"); assert.equal(first.headers["x-companion-frame"], "7");
    assert.deepEqual(asked, [[session, "6"]]);
    for (const [bad, code] of [[{ status: 204 }, 204], [{ status: 409 }, 410], [{ status: 401 }, 502], [{ ...good(), type: "image/bmp" }, 502], [{ ...good(), number: "x" }, 502],
        [{ ...good(), bytes: Buffer.alloc(9) }, 502], [{ ...good(), bytes: Buffer.concat([jpeg.subarray(0, 2), Buffer.alloc(65536), jpeg.subarray(5)]) }, 502]]) {
        result = bad;
        assert.equal((await send("camera/frame", "GET", bound)).code, code);
    }
    for (const [method, headers, code] of [["POST", mutation, 400], ["GET", browser, 400], ["GET", { ...bound, "X-Companion-Frame": "-1" }, 400],
        ["GET", { ...bound, "Sec-Fetch-Site": "cross-site" }, 403]]) assert.equal((await send("camera/frame", method, headers)).code, code);
    result = good(); gate = Promise.withResolvers();
    const waiting = send("camera/frame", "GET", bound);
    while (asked.length < 9) await new Promise((resolve) => setTimeout(resolve, 5));
    assert.equal((await send("camera/frame", "GET", bound)).code, 409);
    assert.equal((await send("motion/nod", "POST", mutation)).code, 202);
    assert.equal((await send("stop", "POST", mutation)).code, 202);
    gate.resolve();
    assert.equal((await waiting).code, 409);
});
