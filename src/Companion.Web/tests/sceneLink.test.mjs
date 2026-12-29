import { mock, test } from "node:test";
import assert from "node:assert/strict";
import { createPhysicalMiddleware } from "../server/physicalDevice.mjs";
import { isDeviceStatus, isSceneAction } from "../src/contracts/physicalDevice.ts";
import { historyLength, remember } from "../src/features/device/robotHistory.ts";
import { SceneLink } from "../src/features/device/sceneLink.ts";

const first = "11111111-2222-4333-8444-555555555555";
const second = "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee";
const report = { pose: "happy", source: "hub", talking: true, rest: "awake", move: "nod", feeling: "enough", pets: 3 };
const status = { connected: true, sessionId: first, armed: true, muted: false, touchCount: 0, lcdReactionsApplied: 0,
    freeHeap: 150000, freePsram: 8200000, lastDisplayAck: null, expressionsSupported: true, expressionReady: true,
    lastExpression: null, dialogExpressions: true, sceneSupported: true, stickSupported: true, robot: report };
const look = { style: "pixel", color: "#63d9ff", motion: true };
const settle = async () => { for (let turn = 0; turn < 8; turn++) await Promise.resolve(); };

function fixture(t, answer = () => true) {
    mock.timers.enable({ apis: ["setTimeout"] });
    t.after(() => mock.timers.reset());
    const sent = [];
    const link = new SceneLink(async (action, session) => { sent.push(session === first ? action : `${action}@other`); return answer(action); });
    return { link, sent, wait: async (milliseconds) => { mock.timers.tick(milliseconds); await settle(); } };
}

test("the look goes to every new session once, only the newest", async (t) => {
    const { link, sent } = fixture(t);
    link.wear(look);
    link.follow({ ...status, sceneSupported: false, stickSupported: false, robot: null }); await settle();
    assert.deepEqual(sent, []);
    link.follow(status);
    link.wear({ ...look, color: "#111111" }); link.wear({ ...look, style: "soft", color: "#ff9ac6" });
    await settle();
    assert.deepEqual(sent, ["look/pixel/63D9FF", "look/soft/FF9AC6"]);
    link.follow(status); link.follow(null); link.follow(status); await settle();
    assert.equal(sent.length, 2);
    link.follow({ ...status, sessionId: second }); await settle();
    assert.equal(sent.at(-1), "look/soft/FF9AC6@other");
});

test("a held stick is repeated and goes back to the middle once", async (t) => {
    const { link, sent, wait } = fixture(t);
    link.steer({ yaw: 1, pitch: 0 }); await wait(500);
    assert.deepEqual(sent, []); // no robot
    link.steer(null); link.follow(status);
    link.steer({ yaw: .5, pitch: -2 }); await settle();
    link.steer({ yaw: -.25, pitch: 0 }); await wait(149);
    assert.deepEqual(sent, ["stick/150/0"]);
    await wait(1); await wait(150);
    assert.deepEqual(sent.slice(1), ["stick/75/100", "stick/75/100"]);
    link.steer(null); await settle(); await wait(1000);
    assert.deepEqual(sent.slice(3), ["stick/100/100"]);
    assert.ok(["stick/0/200", "stick/100/9"].every(isSceneAction) && !["stick/201/0", "stick/01/0", "stick/1"].some(isSceneAction));
});

test("a refused look is offered again with the next status", async (t) => {
    let accept = false;
    const { link, sent } = fixture(t, () => accept);
    link.wear(look); link.follow(status); await settle();
    assert.equal(sent.length, 1);
    accept = true;
    link.follow(status); await settle(); link.follow(status); await settle();
    assert.equal(sent.length, 2);
});

test("the voice is repeated, bridges the pause between two parts and ends once", async (t) => {
    const { link, sent, wait } = fixture(t);
    link.follow(status);
    link.voice(true); await wait(0);
    await wait(1500);
    assert.deepEqual(sent, ["talk-on", "talk-on"]);
    link.voice(false); await wait(300); link.voice(true); await wait(0);
    assert.deepEqual(sent, ["talk-on", "talk-on", "talk-on"]);
    link.voice(false); await wait(500); await wait(5000);
    assert.deepEqual(sent.slice(3), ["talk-off"]);
});

test("without the conversation faces nothing is said, and leaving ends the mouth", async (t) => {
    const { link, sent, wait } = fixture(t);
    link.follow({ ...status, dialogExpressions: false });
    link.voice(true); await wait(0); await wait(1500);
    link.voice(false); await wait(500);
    assert.deepEqual(sent, []);
    link.follow(status); link.voice(true); await wait(0);
    link.dispose(); await wait(9000);
    assert.deepEqual(sent, ["talk-on", "talk-off"]);
});

test("only exact scene actions and exact robot reports pass", () => {
    assert.ok(["talk-on", "talk-off", "look/soft/00FF9A"].every(isSceneAction));
    assert.ok(!["look/soft/00ff9a", "look/round/00FF9A", "look/soft/00FF9A/1", "talk", null].some(isSceneAction));
    assert.equal(isDeviceStatus(status), true);
    for (const robot of [{ ...report, move: "dance" }, { ...report, pose: "x" }, { ...report, extra: 1 }, { ...report, feeling: "bored" }, { ...report, pets: -1 }, {}, undefined])
        assert.equal(isDeviceStatus({ ...status, robot }), false);
    assert.equal(isDeviceStatus({ ...status, sceneSupported: false }), false);
});

test("history keeps the last changes only", () => {
    let history = remember([], null, 0);
    assert.equal(history.length, 0);
    for (let at = 1; at <= 20; at++) history = remember(history, { ...report, talking: at % 2 === 0 }, at);
    assert.equal(history.length, historyLength);
    assert.equal(history[0].at, 20);
    assert.equal(remember(history, { ...report }, 21), history);
});

test("the bridge sends scene actions beside a running command, but not during Stop", async () => {
    const pending = new Map(), calls = [];
    const middleware = createPhysicalMiddleware("a".repeat(64), (_, action) => {
        calls.push(action);
        return new Promise((resolve) => pending.set(action, () => resolve({ status: 202, body: { accepted: true } })));
    });
    const post = (action, session = first) => new Promise((resolve) => {
        const res = { writeHead(code) { this.code = code; }, end() { resolve(this.code); } };
        void middleware({ url: `/api/physical-device/${action}`, method: "POST", socket: { remoteAddress: "127.0.0.1", localAddress: "127.0.0.1" },
            headers: { host: "127.0.0.1:5173", origin: "http://127.0.0.1:5173", "sec-fetch-site": "same-origin", "x-companion-studio": "1", "x-companion-session": session } }, res, () => {});
    });
    const greet = post("greet"), talk = post("talk-on");
    assert.equal(await post("look/soft/FF9AC6"), 409); // one at a time
    pending.get("talk-on")(); pending.get("greet")();
    assert.deepEqual(await Promise.all([greet, talk]), [202, 202]);
    const stop = post("stop");
    assert.equal(await post("talk-on"), 409);
    pending.get("stop")(); assert.equal(await stop, 202);
    assert.equal(await post("look/soft/xyz"), 404);
    assert.equal(await post("talk-on", "nobody"), 400);
    assert.deepEqual(calls, ["greet", "talk-on", "stop"]);
});
