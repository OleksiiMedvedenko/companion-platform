import { test } from "node:test";
import assert from "node:assert/strict";
import { isCapabilityStatus } from "../src/contracts/capabilities.ts";
import { blocker, dailyIds, initialTests, isAlive, RobotTests, testIds } from "../src/features/tests/robotTests.ts";
import { activityText, summaryText } from "../src/features/tests/testTexts.ts";
import { testMessages } from "../src/localization/testMessages.ts";
import { PhysicalUnavailable } from "../src/services/physicalDeviceApi.ts";

const uuid = (number) => `00000000-0000-4000-8000-${String(number).padStart(12, "0")}`;
const names = ["headTouch", "camera", "motion", "idleMotion", "speaker", "microphone"];
const flush = () => new Promise((resolve) => setImmediate(resolve));

function virtualClock() {
    let now = 0;
    let waiting = [];
    return {
        now: () => now,
        sleep: (milliseconds, signal) => new Promise((resolve, reject) => {
            if (signal.aborted) { reject(signal.reason); return; }
            const item = { at: now + milliseconds, resolve };
            waiting.push(item);
            signal.addEventListener("abort", () => { waiting = waiting.filter((other) => other !== item); reject(signal.reason); }, { once: true });
        }),
        async advance(milliseconds) {
            const end = now + milliseconds;
            await flush();
            while (true) {
                waiting.sort((a, b) => a.at - b.at);
                if (!waiting.length || waiting[0].at > end) break;
                const next = waiting.shift();
                now = next.at;
                next.resolve();
                await flush();
            }
            now = end;
            await flush();
        },
    };
}

// A tiny robot with the Host rules that matter to the page.
function fixture(t, { simulated = true, supported = true } = {}) {
    const clock = virtualClock();
    const calls = [];
    const urls = { live: new Set(), revoked: [] };
    let number = 100;
    const robot = {
        clock, calls, urls, session: uuid(1), connected: true, armed: false, stopState: "none", failRead: null, onRequest: null, onStop: null,
        states: { headTouch: "off", camera: "off", motion: "off", idleMotion: "off" }, last: {}, faults: {},
        touches: 0, media: false, snapshot: null, photoTakes: 500, ignoreDisable: false,
        status() {
            const age = robot.snapshot && clock.now() - robot.snapshot.at;
            if (robot.snapshot && age >= 60000) robot.snapshot = null;
            const live = robot.connected;
            return {
                simulated, connected: live, sessionId: live ? robot.session : null, supported: live && supported, armed: live && robot.armed,
                stop: live && !robot.armed ? robot.stopState : "none",
                capabilities: names.map((name) => ({
                    name, advertised: live && supported && name in robot.states, implemented: name in robot.states,
                    state: robot.states[name] ?? "off", secondsLeft: robot.states[name] === "on" ? 60 : null, busy: false,
                    fault: robot.faults[name] ?? null, lastResult: robot.last[name] ?? null,
                })),
                headTouch: { count: robot.touches, lastZone: robot.touches ? 2 : null, lastHeldMs: robot.touches ? 180 : null },
                camera: { mediaConnected: robot.media, view: robot.view ?? "off", viewReason: null, snapshotId: robot.snapshot?.id ?? null,
                    snapshotSecondsLeft: robot.snapshot ? Math.ceil((60000 - age) / 1000) : null },
            };
        },
        reset() {
            robot.armed = false; robot.media = false; robot.snapshot = null;
            robot.states = { headTouch: "off", camera: "off", motion: "off", idleMotion: "off" };
        },
    };
    const later = (milliseconds, action) => void clock.sleep(milliseconds, new AbortController().signal).then(action);
    const transport = {
        read: async () => {
            if (robot.failRead) throw robot.failRead;
            const status = robot.status();
            assert.ok(isCapabilityStatus(status), "the fake robot follows the contract");
            return status;
        },
        arm: async () => { calls.push("arm"); robot.armed = true; robot.stopState = "none"; return true; },
        stop: async (session) => {
            calls.push("stop");
            if (robot.onStop) return robot.onStop();
            if (session !== robot.session) return false;
            robot.reset(); robot.stopState = "pending";
            later(100, () => { robot.stopState = "confirmed"; });
            return true;
        },
        leave: () => { calls.push("leave"); },
        request: async (action, session) => {
            calls.push(action);
            assert.equal(session, robot.session);
            const id = uuid(++number);
            const [, name, verb] = action === "camera/capture" ? [null, "camera", "capture"]
                : action.startsWith("motion/") ? [null, "motion", "move"] : action.split("/");
            const result = (value, reason = null) => { robot.last[name] = { id, action: verb, result: value, reason }; };
            const answer = { accepted: true, reason: null, requestId: id };
            const custom = robot.onRequest?.(action, id, result);
            if (custom) return custom === true ? answer : custom;
            if (verb === "enable") {
                robot.states[name] = "pending"; result("pending");
                later(100, () => { robot.states[name] = "on"; result("applied"); if (name === "camera") robot.media = true; });
            } else if (verb === "disable") {
                if (!robot.ignoreDisable) { robot.states[name] = "off"; if (name === "camera") robot.media = false; }
                result("applied");
            } else if (verb === "recover") {
                robot.states[name] = "off"; robot.faults = {}; result("applied");
            } else if (verb === "move") {
                result("running");
                later(300, () => { if (robot.states.motion === "on") result("completed"); });
            } else {
                result("running");
                later(robot.photoTakes, () => {
                    if (robot.states.camera !== "on") return;
                    robot.snapshot = { id, at: clock.now() }; result("completed");
                });
            }
            return answer;
        },
        photo: async (_, id) => { calls.push("photo"); assert.equal(id, robot.snapshot.id); return new Blob(["x"]); },
    };
    const images = {
        create: () => { const url = `blob:${++number}`; urls.live.add(url); return url; },
        revoke: (url) => { assert.ok(urls.live.delete(url)); urls.revoked.push(url); },
    };
    let state = initialTests;
    const tests = new RobotTests(transport, (next) => { state = next; }, clock, images);
    t.after(() => tests.dispose());
    return { robot, tests, clock, state: () => state, steps: (id) => state.cards[id].steps.map((step) => `${step.id}:${step.state}`) };
}

test("opening, polling and reconnecting never start anything", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    tests.start();
    await clock.advance(5000);
    robot.connected = false;
    await clock.advance(3000);
    assert.equal(state().status.connected, false);
    robot.connected = true; robot.session = uuid(2);
    await clock.advance(5000);
    robot.failRead = new Error("host gone");
    await clock.advance(3000);
    assert.equal(state().link, "offline");
    robot.failRead = new PhysicalUnavailable(true);
    await clock.advance(3000);
    assert.equal(state().link, "disabled");
    assert.deepEqual(robot.calls, []);
});

test("connection test turns nothing on and reports a missing robot", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.run("connection"); await clock.advance(5000);
    assert.deepEqual(state().cards.connection.result, { outcome: "passed", facts: {} });
    robot.connected = false;
    void tests.run("connection"); await clock.advance(5000);
    assert.deepEqual(state().cards.connection.result, { outcome: "failed", problem: "disconnected" });
    assert.equal(blocker(state(), "touch"), "disconnected");
    await tests.run("touch");
    assert.deepEqual(robot.calls, []);
});

test("touch test enables only the head sensor, reports the touch and turns it off", async (t) => {
    const { robot, tests, clock, state, steps } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.run("touch"); await clock.advance(3000);
    assert.equal(state().running, "touch");
    assert.ok(state().cards.touch.seconds < 30);
    void tests.run("photo"); // refused while another test runs
    robot.touches = 1;
    await clock.advance(1500);
    assert.deepEqual(state().cards.touch.result, { outcome: "passed", facts: { zone: 2, heldMs: 180 } });
    assert.deepEqual(steps("touch"), ["wake:done", "touchOn:done", "touch:done", "off:done"]);
    assert.deepEqual(robot.calls, ["arm", "capability/headTouch/enable", "capability/headTouch/disable"]);
    assert.equal(state().running, null);
});

test("no touch fails after the limit and still turns the sensor off", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.run("touch"); await clock.advance(33000);
    assert.deepEqual(state().cards.touch.result, { outcome: "failed", problem: "noTouch" });
    assert.equal(robot.states.headTouch, "off");
    assert.equal(robot.calls.at(-1), "capability/headTouch/disable");
});

test("photo is shown once, counted down and revoked on expiry", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.run("photo"); await clock.advance(3000);
    assert.equal(state().cards.photo.result.outcome, "passed");
    assert.equal(robot.states.camera, "off");
    assert.deepEqual(robot.calls, ["arm", "capability/camera/enable", "camera/capture", "photo", "capability/camera/disable"]);
    const before = state().photo.secondsLeft;
    await clock.advance(10000);
    assert.ok(state().photo.secondsLeft <= before - 9);
    await clock.advance(60000);
    assert.equal(state().photo, null);
    assert.equal(state().photoEnd, "expired");
    assert.equal(robot.urls.live.size, 0); assert.equal(robot.urls.revoked.length, 1);
});

test("photo is revoked on disconnect, on a new session and on leaving", async (t) => {
    for (const end of ["disconnect", "session", "leave"]) {
        const { robot, tests, clock, state } = fixture(t);
        tests.start(); await clock.advance(10);
        void tests.run("photo"); await clock.advance(3000);
        assert.equal(robot.urls.live.size, 1);
        if (end === "disconnect") robot.connected = false;
        if (end === "session") robot.session = uuid(9);
        if (end === "leave") tests.dispose();
        await clock.advance(1500);
        assert.equal(robot.urls.live.size, 0, end); assert.equal(state().photo, null);
        assert.equal(robot.calls.includes("leave"), false);
    }
});

test("Stop during a photo cancels at once, drops the result and confirms", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    robot.photoTakes = 7000;
    tests.start(); await clock.advance(10);
    void tests.run("photo"); await clock.advance(3000);
    assert.equal(state().running, "photo");
    void tests.stop();
    assert.equal(robot.calls.at(-1), "stop"); // sent before anything is awaited
    assert.equal(state().stop, "sending");
    assert.deepEqual(state().cards.photo.result, { outcome: "stopped" });
    await clock.advance(1000);
    assert.equal(state().stop, "stopped");
    const count = robot.calls.length;
    await clock.advance(20000);
    assert.equal(robot.calls.length, count);
    assert.equal(state().photo, null); assert.equal(robot.urls.live.size, 0);
});

test("a request that lands after Stop is stopped again", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    let arrive;
    tests.transport.arm = () => { robot.calls.push("arm"); return new Promise((resolve) => { arrive = () => { robot.armed = true; resolve(true); }; }); };
    tests.start(); await clock.advance(10);
    void tests.run("touch"); await clock.advance(10);
    void tests.stop(); await clock.advance(10);
    arrive(); await clock.advance(1000);
    assert.deepEqual(robot.calls, ["arm", "stop", "stop"]);
    assert.equal(robot.armed, false); assert.equal(state().stop, "stopped");
});

test("Stop works without a robot, without the Host and never claims an unconfirmed stop", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    robot.connected = false;
    tests.start(); await clock.advance(10);
    void tests.stop(); await clock.advance(1000);
    assert.equal(state().stop, "nothing");
    robot.failRead = new Error("host gone");
    void tests.stop(); await clock.advance(10000);
    assert.equal(state().stop, "unconfirmed");
    robot.failRead = null; robot.connected = true; robot.armed = true; robot.onStop = () => false;
    await clock.advance(2000);
    void tests.stop(); await clock.advance(10000);
    assert.equal(state().stop, "unconfirmed");
});

test("camera failure is explained and the next press recovers first", async (t) => {
    const { robot, tests, clock, state, steps } = fixture(t);
    robot.onRequest = (action, id, result) => {
        if (action !== "camera/capture") return false;
        robot.states.camera = "fault"; robot.faults = { camera: "hardware" }; result("failed", "hardware");
        return true;
    };
    tests.start(); await clock.advance(10);
    void tests.run("photo"); await clock.advance(3000);
    assert.deepEqual(state().cards.photo.result, { outcome: "failed", problem: "cameraFault" });
    assert.equal(robot.calls.includes("capability/camera/recover"), false);
    robot.onRequest = null;
    void tests.run("photo"); await clock.advance(3000);
    assert.equal(state().cards.photo.result.outcome, "passed");
    assert.equal(steps("photo")[1], "repair:done");
});

test("a fault that only a restart clears is said plainly", async (t) => {
    for (const [fault, first, second] of [["initFailed", "needsRestart", "needsRestart"], ["hardware", "cameraFault", "needsRestart"], ["timeout", "cameraFault", "busy"]]) {
        const { robot, tests, clock, state } = fixture(t);
        robot.onRequest = (action, id, result) => {
            if (action === "camera/capture") { robot.states.camera = "fault"; robot.faults = { camera: fault }; result("failed", "hardware"); return true; }
            if (action === "capability/camera/recover") { result("rejected", "busy"); return true; }
            return false;
        };
        tests.start(); await clock.advance(10);
        void tests.run("photo"); await clock.advance(8000);
        assert.deepEqual(state().cards.photo.result, { outcome: "failed", problem: first });
        void tests.run("photo"); await clock.advance(8000);
        assert.deepEqual(state().cards.photo.result, { outcome: "failed", problem: second });
        assert.equal(robot.calls.filter((call) => call === "camera/capture").length, 1);
    }
});

test("a test waits for the robot to confirm the last Stop before starting", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    robot.stopState = "pending";
    tests.start(); await clock.advance(10);
    void tests.run("photo"); await clock.advance(1000);
    assert.equal(robot.calls.includes("arm"), false);
    robot.stopState = "confirmed"; await clock.advance(3000);
    assert.equal(state().cards.photo.result.outcome, "passed");
    robot.reset(); robot.stopState = "pending"; robot.calls.length = 0;
    void tests.run("touch"); await clock.advance(6000);
    assert.deepEqual(state().cards.touch.result, { outcome: "failed", problem: "notStopped" });
    assert.equal(robot.calls.includes("arm"), false);
});

test("lost reply, disconnect and slow photo end plainly and are never repeated", async (t) => {
    const cases = [
        ["noAnswer", (robot, result) => { robot.states.camera = "off"; result("noAck"); }],
        ["disconnected", (robot) => { robot.connected = false; robot.reset(); }],
        ["photoSlow", (robot, result) => { result("running"); }],
        ["photoFailed", (robot, result) => { result("failed", "byteCount"); }],
    ];
    for (const [problem, act] of cases) {
        const { robot, tests, clock, state } = fixture(t);
        robot.onRequest = (action, id, result) => { if (action !== "camera/capture") return false; act(robot, result); return true; };
        tests.start(); await clock.advance(10);
        void tests.run("photo"); await clock.advance(25000);
        assert.deepEqual(state().cards.photo.result, { outcome: "failed", problem });
        assert.equal(robot.calls.filter((call) => call === "camera/capture").length, 1);
        assert.notEqual(robot.states.camera, "on");
    }
});

test("a capability that does not turn off fails the test and stops the robot", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    robot.ignoreDisable = true;
    tests.start(); await clock.advance(10);
    void tests.run("photo"); await clock.advance(10000);
    assert.deepEqual(state().cards.photo.result, { outcome: "failed", problem: "notOff" });
    assert.equal(robot.calls.at(-1), "stop"); assert.equal(robot.states.camera, "off");
});

test("Stop test passes only after everything is confirmed off", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.run("stop"); await clock.advance(3000);
    assert.equal(state().cards.stop.result.outcome, "passed");
    assert.deepEqual(robot.calls, ["arm", "capability/headTouch/enable", "stop"]);
    robot.onStop = () => true;
    void tests.run("stop"); await clock.advance(20000);
    assert.equal(state().cards.stop.result.problem, "notStopped");
});

test("Stop is not reported before the robot itself confirms it", async (t) => {
    for (const supported of [true, false]) {
        const { robot, tests, clock, state } = fixture(t, { supported });
        // Everything already looks off, only the robot's answer is missing.
        robot.onStop = () => { robot.reset(); robot.stopState = "pending"; return true; };
        robot.armed = true;
        tests.start(); await clock.advance(10);
        void tests.stop(); await clock.advance(3000);
        assert.equal(state().stop, "sending");
        assert.equal(activityText(testMessages["en-US"], state()), testMessages["en-US"].stopSending);
        await clock.advance(7000);
        assert.equal(state().stop, "unconfirmed");
        void tests.run("stop"); await clock.advance(20000);
        assert.deepEqual(state().cards.stop.result, { outcome: "failed", problem: "notStopped" });
    }
});

test("a camera fault is never reported as off, even after a confirmed Stop", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    robot.onStop = () => {
        robot.reset(); robot.stopState = "confirmed";
        robot.states.camera = "fault"; robot.faults = { camera: "initFailed" };
        return true;
    };
    tests.start(); await clock.advance(10);
    void tests.stop(); await clock.advance(1000);
    assert.equal(state().stop, "cameraUnsure");
    assert.deepEqual(robot.calls, ["stop"]); // confirmed, so it is not repeated
    assert.equal(activityText(testMessages["en-US"], state()), testMessages["en-US"].problems.cameraUnsure.what);
    void tests.run("stop"); await clock.advance(20000);
    assert.deepEqual(state().cards.stop.result, { outcome: "failed", problem: "cameraUnsure" });
});

test("Check everything runs the camera and moves only on the simulator and shows the photo before Stop", async (t) => {
    const real = fixture(t, { simulated: false });
    real.tests.start(); await real.clock.advance(10);
    await real.tests.runAll();
    assert.deepEqual(real.robot.calls, []);
    void real.tests.runAll(dailyIds); await real.clock.advance(4500);
    real.robot.touches = 1; await real.clock.advance(20000);
    assert.deepEqual(dailyIds.map((id) => real.state().cards[id].result.outcome), ["passed", "passed", "passed"]);
    assert.equal(real.robot.calls.some((call) => /camera|motion/.test(JSON.stringify(call))), false);
    const { robot, tests, clock, state } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.runAll(); await clock.advance(4500);
    robot.touches = 1;
    await clock.advance(7000);
    assert.equal(state().running, "stop"); assert.ok(state().photo);
    await clock.advance(20000);
    assert.deepEqual(testIds.map((id) => state().cards[id].result.outcome), ["passed", "passed", "passed", "passed", "passed"]);
    assert.equal(state().cards.alive.result, null);
    assert.equal(state().photo, null); assert.equal(state().all, false); assert.equal(robot.armed, false);
});

test("the head test makes five named moves and turns movement off", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.run("head"); await clock.advance(6000);
    assert.equal(state().cards.head.result.outcome, "passed");
    assert.deepEqual(robot.calls, ["arm", "capability/motion/enable", "motion/left", "motion/right", "motion/nod", "motion/shake", "motion/center", "capability/motion/disable"]);
    assert.equal(robot.states.motion, "off");
});

test("a failed or refused head move is not blamed on the camera, and movement is turned off", async (t) => {
    for (const [answer, problem] of [["failed", "headFault"], ["muted", "muted"], ["silent", "headFault"]]) {
        const { robot, tests, clock, state } = fixture(t);
        robot.onRequest = (action, _, result) => {
            if (action !== "motion/right") return null;
            if (answer === "muted") return { accepted: false, reason: "muted", requestId: null };
            result(answer === "failed" ? "failed" : "running", answer === "failed" ? "hardware" : null);
            return true;
        };
        tests.start(); await clock.advance(10);
        void tests.run("head"); await clock.advance(20000);
        assert.deepEqual(state().cards.head.result, { outcome: "failed", problem });
        assert.equal(robot.calls.at(-1), "capability/motion/disable");
    }
});

test("lively mode stays on after the switch, next to other tests, until it is switched off or stopped", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.run("alive"); await clock.advance(2000);
    assert.deepEqual(state().cards.alive.result, { outcome: "passed", facts: { alive: true } });
    void tests.run("head"); await clock.advance(6000);
    assert.equal(state().cards.head.result.outcome, "passed");
    assert.equal(isAlive(state().status), true);
    void tests.run("alive"); await clock.advance(2000);
    assert.deepEqual(state().cards.alive.result, { outcome: "passed", facts: { alive: false } });
    assert.equal(robot.calls.at(-1), "capability/idleMotion/disable");
    void tests.run("alive"); await clock.advance(2000);
    void tests.stop(); await clock.advance(2000);
    assert.equal(state().stop, "stopped"); assert.equal(isAlive(state().status), false);
});

test("an older robot can check the connection and Stop, but not touch or photo", async (t) => {
    const { robot, tests, clock, state } = fixture(t, { simulated: false, supported: false });
    tests.start(); await clock.advance(10);
    assert.equal(blocker(state(), "photo"), "unsupported");
    void tests.run("stop"); await clock.advance(3000);
    assert.equal(state().cards.stop.result.outcome, "passed");
    assert.deepEqual(robot.calls, ["arm", "stop"]);
});

test("leaving during a test asks the robot to stop once", async (t) => {
    const { robot, tests, clock } = fixture(t);
    tests.start(); await clock.advance(10);
    void tests.run("touch"); await clock.advance(1000);
    tests.dispose(); await clock.advance(60000);
    assert.deepEqual(robot.calls, ["arm", "capability/headTouch/enable", "leave"]);
});

test("summary is plain text without identifiers, and texts exist in every language", async (t) => {
    const { robot, tests, clock, state } = fixture(t);
    assert.equal(summaryText(testMessages["uk-UA"], "uk-UA", state(), new Date()), null);
    tests.start(); await clock.advance(10);
    void tests.run("photo"); await clock.advance(3000);
    for (const [locale, messages] of Object.entries(testMessages)) {
        const text = summaryText(messages, locale, state(), new Date(2026, 11, 26, 14, 5));
        assert.ok(text.includes(messages.simulator)); assert.ok(text.includes(messages.notRun));
        assert.doesNotMatch(text, /[0-9a-f]{8}-|blob:|http|[{}]/);
        assert.equal(text.includes(robot.session), false);
    }
    const paths = (value, path = "") => typeof value === "string" ? [value.trim() ? path : `empty ${path}`]
        : Object.entries(value).flatMap(([key, item]) => paths(item, `${path}.${key}`));
    const slots = (value) => typeof value === "string" ? (value.match(/\{\w+\}/g) ?? []).sort().join() : Object.values(value).map(slots).join("|");
    for (const messages of Object.values(testMessages)) {
        assert.deepEqual(paths(messages).sort(), paths(testMessages["uk-UA"]).sort());
        assert.equal(slots(messages), slots(testMessages["uk-UA"]));
    }
});
