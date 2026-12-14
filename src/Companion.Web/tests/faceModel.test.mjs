import assert from "node:assert/strict";
import { test } from "node:test";
import {
  expressions,
  eyePath,
  isColor,
  mouthPaths,
  palette,
  randomDelay,
  randomGaze,
} from "../src/features/face/faceModel.ts";

test("all expressions have independent eye and mouth geometry", () => {
    for (const expression of expressions) {
        assert.match(eyePath(expression, "left"), /^M/);
        assert.match(eyePath(expression, "right"), /^M/);
        assert.match(mouthPaths[expression], /^M/);
    }
    assert.notEqual(eyePath("angry", "left"), eyePath("angry", "right"));
    assert.notEqual(eyePath("sad", "left"), eyePath("sad", "right"));
});
test("random delay respects boundaries and varies by sample", () => {
    assert.equal(
        randomDelay(2200, 8500, () => 0),
        2200,
    );
    assert.equal(
        randomDelay(2200, 8500, () => 1),
        8500,
    );
    assert.equal(
        randomDelay(2200, 8500, () => 0.5),
        5350,
    );
});
test("gaze remains within display limits", () => {
    assert.deepEqual(
        randomGaze(() => 0),
        { x: -12, y: -6 },
    );
    assert.deepEqual(
        randomGaze(() => 1),
        { x: 12, y: 6 },
    );
    assert.deepEqual(
        randomGaze(() => 0.5),
        { x: 0, y: 0 },
    );
});
test("only six digit colors are accepted", () => {
    for (const color of palette) assert.equal(isColor(color), true);
    for (const color of ["red", "#fff", "url(a)", "#12345678", ""])
        assert.equal(isColor(color), false);
});
