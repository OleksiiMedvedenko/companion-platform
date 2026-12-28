import { test } from "node:test";
import assert from "node:assert/strict";
import { keyPush, toRobot } from "../src/features/hub/stick.ts";

test("arrow keys push the stick, opposite keys cancel out", () => {
    assert.deepEqual(keyPush(new Set(["ArrowRight"])), { x: 1, y: 0 });
    assert.deepEqual(keyPush(new Set(["ArrowRight", "ArrowLeft"])), { x: 0, y: 0 });
    const corner = keyPush(new Set(["ArrowUp", "ArrowLeft"]));
    assert.ok(Math.abs(Math.hypot(corner.x, corner.y) - 1) < 1e-9 && corner.x < 0 && corner.y > 0);
});

test("facing the robot mirrors left and right, up stays up", () => {
    assert.deepEqual(toRobot({ x: .5, y: 1 }, true), { yaw: .5, pitch: 1 });
    assert.deepEqual(toRobot({ x: .5, y: 1 }, false), { yaw: -.5, pitch: 1 });
});
