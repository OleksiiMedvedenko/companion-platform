import assert from "node:assert/strict";
import test from "node:test";
import { canStart, parseReadiness, readyLines } from "../src/features/hub/readiness.ts";

const host = { model: "ready", voices: ["uk-UA", "pl-PL", "en-US"], pairingDays: 6 };
const good = { pc: "online", held: false, host, robot: { connected: true, faces: true }, capabilities: true, disabled: false };
const states = (input) => Object.fromEntries(readyLines({ ...good, ...input }).map((line) => [line.id, line.advice ?? line.state]));

test("everything known and fine allows the start", () => {
    assert.deepEqual(states({}), { pc: "ok", model: "ok", voices: "ok", robot: "ok", build: "ok", pairing: "ok" });
    assert.equal(canStart(readyLines(good)), true);
});

test("each fault gives one advice and blocks the start", () => {
    const faults = [
        [{ pc: "offline" }, "pc", "pcOffline"], [{ held: true }, "held", "held"],
        [{ host: { ...host, model: "offline" } }, "model", "modelOffline"], [{ host: { ...host, model: "missing" } }, "model", "modelMissing"],
        [{ robot: { connected: false, faces: false } }, "robot", "robotOff"], [{ disabled: true, robot: null }, "robot", "robotDisabled"],
        [{ robot: { connected: true, faces: false } }, "build", "buildOld"],
    ];
    for (const [input, id, advice] of faults) {
        assert.equal(states(input)[id], advice);
        assert.equal(canStart(readyLines({ ...good, ...input })), false, advice);
    }
});

test("unknown is shown as waiting and never as fine", () => {
    for (const input of [{ pc: "checking" }, { host: null }, { robot: null }, { capabilities: null }]) {
        assert.ok(readyLines({ ...good, ...input }).some((line) => line.state === "wait"));
        assert.equal(canStart(readyLines({ ...good, ...input })), false);
    }
});

test("warnings advise but do not block", () => {
    const warnings = [
        [{ host: { ...host, model: "notLoaded" } }, "model", "modelNotLoaded"], [{ host: { ...host, voices: ["uk-UA"] } }, "voices", "voicesMissing"],
        [{ host: { ...host, pairingDays: 1 } }, "pairing", "pairingSoon"], [{ host: { ...host, pairingDays: 0 } }, "pairing", "pairingOver"],
        [{ capabilities: false }, "build", "buildOld"],
    ];
    for (const [input, id, advice] of warnings) {
        assert.equal(states(input)[id], advice);
        assert.equal(canStart(readyLines({ ...good, ...input })), true, advice);
    }
    assert.equal(states({ host: { ...host, pairingDays: 2 } }).pairing, "ok");
    assert.equal(states({ host: { ...host, pairingDays: null } }).pairing, undefined);
});

test("only a complete answer of the Host is used", () => {
    assert.deepEqual(parseReadiness(host), host);
    for (const value of [null, [], {}, { ...host, model: "x" }, { ...host, voices: ["ru-RU"] }, { ...host, pairingDays: -1 }, { ...host, pairingDays: 1.5 }])
        assert.equal(parseReadiness(value), null);
});
