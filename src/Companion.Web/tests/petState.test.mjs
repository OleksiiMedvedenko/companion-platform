import assert from "node:assert/strict";
import { test } from "node:test";
import { isPetState } from "../src/contracts/petState.ts";

const valid = {
    mood: 58,
    boredom: 45,
    emotion: "happy",
    revision: 1,
    outputGeneration: 0,
    isMuted: false,
    isStopped: false,
    privacyMode: "guest",
    deviceMode: "simulated",
};
test("accepts the v1 state and additive fields", () =>
    assert.equal(isPetState({ ...valid, lastTouchAt: null }), true));
test("rejects invalid scores and counters", () => {
    for (const patch of [
        { mood: 101 },
        { boredom: -1 },
        { revision: 1.1 },
        { outputGeneration: -1 },
        { mood: "58" },
    ])
        assert.equal(isPetState({ ...valid, ...patch }), false);
});
test("rejects missing policy data and unsupported values", () => {
    for (const patch of [
        { emotion: "angry" },
        { isStopped: undefined },
        { isMuted: "false" },
        { privacyMode: "owner" },
        { deviceMode: "physical" },
    ])
        assert.equal(isPetState({ ...valid, ...patch }), false);
    assert.equal(isPetState(null), false);
});
