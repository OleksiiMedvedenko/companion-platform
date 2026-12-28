import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { EventEmitter } from "node:events";
import { readFileSync } from "node:fs";
import { PassThrough } from "node:stream";
import test from "node:test";
import { createTrialMonitor, trialSteps } from "../server/trialMonitor.mjs";
import { parseTrial, timeText } from "../src/features/tests/trial.ts";
import { numbered, steps, trialMessages } from "../src/localization/trialMessages.ts";

const headers = { host: "127.0.0.1:5173", "sec-fetch-site": "same-origin", "x-companion-studio": "1", origin: "http://127.0.0.1:5173" };
const socket = { remoteAddress: "127.0.0.1", localAddress: "127.0.0.1" };
function fixture() {
    const made = [];
    let time = 0;
    const monitor = createTrialMonitor(() => {
        const child = Object.assign(new EventEmitter(), { stdin: new PassThrough(), stdout: new PassThrough(), killed: false, kill() { this.killed = true; } });
        made.push(child); return child;
    }, () => time);
    const call = (action, method = action === "status" ? "GET" : "POST", change = {}) => {
        let code, body;
        monitor.middleware({ url: "/api/trial/" + action, method, headers: { ...headers, ...change }, socket },
            { writeHead: (value) => { code = value; }, end: (text) => { body = JSON.parse(text); } }, () => { code = "next"; });
        return { code, body };
    };
    return { made, call, monitor, pass: (ms) => { time += ms; } };
}
const tick = () => new Promise((resolve) => setImmediate(resolve));

test("the guide, the bridge and Studio know the same steps", () => {
    const guide = readFileSync(new URL("../../../scripts/companion_trial_guide.py", import.meta.url), "utf8");
    const table = guide.slice(guide.indexOf("STEPS = {"), guide.indexOf("FINAL ="));
    const python = [...table.matchAll(/^ {4}"(\w+)":/gm)].map((match) => match[1]);
    assert.deepEqual([...steps].sort(), [...python, "timeout", "noPort", "lost"].sort());
    assert.deepEqual(trialSteps, [...steps]);
    for (const step of numbered) assert.match(table, new RegExp(`"${step}": "STEP ${numbered.indexOf(step) + 1} of ${numbered.length}:`));
    for (const text of Object.values(trialMessages)) assert.ok(steps.every((step) => text.steps[step].length > 5));
});

test("one reader at a time, known steps only, and the time goes down", async () => {
    const { made, call, pass } = fixture();
    assert.deepEqual(call("status").body, { running: false, step: null, secondsLeft: null });
    assert.equal(call("start").code, 200); assert.equal(call("start").code, 409); assert.equal(made.length, 1);
    made[0].stdout.write('{"step":"arm","le'); made[0].stdout.write('ft":500}\n{"step":"<b>","left":1}\nnoise\n'); await tick();
    pass(3000);
    assert.deepEqual(call("status").body, { running: true, step: "arm", secondsLeft: 497 });
    assert.deepEqual(parseTrial(call("status").body), call("status").body);
    made[0].stdout.write('{"step":"done","left":null}\n'); await tick(); made[0].emit("close", 0);
    assert.deepEqual(call("status").body, { running: false, step: "done", secondsLeft: null });
});

test("a crash is shown, and ending closes the reader", async () => {
    const { made, call } = fixture();
    call("start"); made[0].emit("close", 1);
    assert.equal(call("status").body.step, "lost");
    call("start"); assert.equal(call("end").body.running, false);
    assert.equal(made[1].killed, true); assert.equal(made[1].stdin.writableEnded, true);
    made[1].emit("close", 1); assert.equal(call("status").body.step, null);
});

test("only Studio itself may start the reader", () => {
    const { made, call } = fixture();
    for (const change of [{ origin: "http://evil.example" }, { origin: undefined }, { "x-companion-studio": undefined }, { host: "localhost:5173" }, { "sec-fetch-site": "cross-site" }])
        assert.equal(call("start", "POST", change).code, 403);
    assert.equal(call("start", "GET").code, 400); assert.equal(call("other").code, 404); assert.equal(made.length, 0);
});

test("a damaged answer is not shown", () => {
    for (const value of [null, {}, { running: true, step: "x", secondsLeft: null }, { running: 1, step: null, secondsLeft: null }, { running: true, step: null, secondsLeft: -1 }])
        assert.equal(parseTrial(value), null);
    assert.equal(timeText(65), "1:05");
});

test("the Python reader reports a missing port and ends cleanly", { skip: process.platform !== "win32" }, async () => {
    const script = new URL("../../../scripts/trial-monitor.py", import.meta.url).pathname.slice(1);
    const child = spawn("py", ["-3.12", "-B", decodeURIComponent(script), "--port", "COM250"], { stdio: ["pipe", "pipe", "ignore"] });
    let out = ""; child.stdout.on("data", (text) => { out += text; });
    assert.equal(await new Promise((resolve) => child.on("close", resolve)), 0);
    assert.equal(JSON.parse(out).step, "noPort");
});
