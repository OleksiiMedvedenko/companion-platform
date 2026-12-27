import assert from "node:assert/strict";
import test from "node:test";
import { createDrowsy, drowsyFrame, drowsyModes, sampleLids, stillLids } from "../src/features/face/drowsyModel.ts";
import { stillFrame } from "../src/features/face/faceAnimation.ts";
import { poses } from "../src/features/face/faceModel.ts";

const seeded = () => {
    let seed = 7;
    return () => (seed = (seed * 1664525 + 1013904223) >>> 0) / 4294967296;
};
function watch(mode, minutes) {
    const drowsy = createDrowsy(mode, 0, seeded());
    const seen = { left: 0, right: 0, open: 0, shut: 0 };
    let before = { left: 0, right: 0 }, scene = drowsy.scene;
    for (let now = 0; now < minutes * 60000; now += 20) {
        const lids = sampleLids(drowsy, now);
        assert.ok(Math.abs(lids.left - before.left) < 0.1 && Math.abs(lids.right - before.right) < 0.1);
        if (drowsy.scene !== scene) {
            if (scene === "peek") seen[before.left < 0.11 ? "left" : "right"] += 1;
            if (scene === "open" && before.left === 0 && before.right === 0) seen.open += 1;
            if (scene === "shut" && before.left === 1 && before.right === 1) seen.shut += 1;
            scene = drowsy.scene;
        }
        before = lids;
    }
    return seen;
}
test("fighting sleep: shuts, peeks with either eye and opens wide", () => {
    const seen = watch("drowsy", 30);
    assert.ok(seen.left > 5 && seen.right > 5 && seen.open > 15 && seen.shut > 40, JSON.stringify(seen));
});
test("one eye: only peeks", () => {
    const seen = watch("peek", 5);
    assert.ok(seen.left > 5 && seen.right > 5 && seen.open === 0, JSON.stringify(seen));
});
test("each eye is the calm or the sleepy one", () => {
    const calm = stillFrame("neutral");
    const peek = drowsyFrame({ ...calm, openness: 0.1 }, { left: 0, right: 1 });
    assert.deepEqual(peek.pose.left, poses.neutral.left);
    assert.deepEqual(peek.pose.right, poses.sleepy.right);
    assert.equal(peek.openness, 1);
    assert.deepEqual(drowsyFrame(calm, { left: 0, right: 0 }), calm);
    for (const mode of drowsyModes) assert.notDeepEqual(drowsyFrame(calm, stillLids(mode)).pose, calm.pose);
});
