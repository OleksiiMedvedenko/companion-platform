import assert from "node:assert/strict";
import { test } from "node:test";
import {
  blinkOpenness,
  changeExpression,
  createAnimation,
  gazeEnvelope,
  poseAt,
  sampleFrame,
  stillFrame,
} from "../src/features/face/faceAnimation.ts";
import {
  blendPose,
  display,
  expressions,
  matrixDots,
  poses,
  transformContour,
} from "../src/features/face/faceModel.ts";
import { pollDelay } from "../src/features/host/pollTiming.ts";

test("all poses have compatible closed cubic contours and matrix representation", () => {
    for (const expression of expressions) {
        const { left, right, mouth } = poses[expression];
        for (const shape of [left, right, mouth]) {
            assert.equal(shape.length, 13);
            assert.deepEqual(shape[0], shape[12]);
            assert.ok(shape.flat().every(Number.isFinite));
            assert.ok(shape[0][0] < 0 && shape[6][0] > 0);
        }
        for (const [shape, x, y] of [
            [left, 101, 100],
            [right, 219, 100],
            [mouth, 160, 159],
        ]) {
            const dots = matrixDots(transformContour(shape, x, y));
            assert.ok(dots.length > 0, `${expression} matrix contour is empty`);
            for (const [px, py] of dots) {
                assert.equal(px % display.dotPitch, display.dotPitch / 2);
                assert.equal(py % display.dotPitch, display.dotPitch / 2);
                assert.ok(
                    px > 0 &&
                        px < display.width &&
                        py > 0 &&
                        py < display.height,
                );
            }
        }
    }
});
test("pose blend has exact endpoints and continuous intermediate geometry", () => {
    for (const from of expressions)
        for (const to of expressions) {
            assert.deepEqual(blendPose(poses[from], poses[to], 0), poses[from]);
            const middle = blendPose(poses[from], poses[to], 0.5);
            assert.ok(middle.left[0][0] < middle.left[6][0]);
            assert.ok(middle.right[0][0] < middle.right[6][0]);
            assert.deepEqual(blendPose(poses[from], poses[to], 1), poses[to]);
        }
});
test("interrupted pose transition continues from the currently displayed shape", () => {
    const engine = createAnimation("neutral", 0, () => 0.5);
    changeExpression(engine, "happy", 100);
    const middle = poseAt(engine, 250);
    changeExpression(engine, "sad", 250);
    assert.deepEqual(poseAt(engine, 250), middle);
    assert.deepEqual(poseAt(engine, 610), poses.sad);
});
test("blink has a smooth close and reopen and a nonzero minimum", () => {
    assert.equal(blinkOpenness(-1, 200), 1);
    assert.ok(blinkOpenness(42, 200) > 0.1 && blinkOpenness(42, 200) < 1);
    assert.ok(Math.abs(blinkOpenness(84, 200) - 0.1) < 1e-8);
    assert.ok(blinkOpenness(150, 200) > 0.1 && blinkOpenness(150, 200) < 1);
    assert.equal(blinkOpenness(200, 200), 1);
});
test("gaze envelope settles in and out rather than snapping", () => {
    assert.equal(gazeEnvelope(0, 500), 0);
    assert.equal(gazeEnvelope(110, 500), 0.5);
    assert.equal(gazeEnvelope(220, 500), 1);
    assert.equal(gazeEnvelope(720, 500), 1);
    assert.equal(gazeEnvelope(910, 500), 0.5);
    assert.equal(gazeEnvelope(1100, 500), 0);
});
test("seeded idle timing varies and remains bounded across a long session", () => {
    let seed = 12;
    const random = () => {
        seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
        return seed / 2 ** 32;
    };
    const engine = createAnimation("neutral", 0, random);
    const blinkStarts = new Set(),
        gazeStarts = new Set();
    for (let ms = 0; ms < 60000; ms += 16) {
        const frame = sampleFrame(engine, ms);
        assert.ok(frame.openness >= 0.099 && frame.openness <= 1);
        assert.ok(Math.abs(frame.gaze.x) <= 12 && Math.abs(frame.gaze.y) <= 6);
        blinkStarts.add(engine.nextBlink);
        gazeStarts.add(engine.nextGaze);
    }
    assert.ok(blinkStarts.size > 5 && gazeStarts.size > 5);
    assert.ok(
        new Set(
            [...blinkStarts].slice(1).map((v, i) => v - [...blinkStarts][i]),
        ).size > 2,
    );
});
test("sleeping avoids regular blinks and static frame disables all idle movement", () => {
    const engine = createAnimation("sleepy", 0, () => 0.5);
    assert.equal(sampleFrame(engine, engine.nextBlink + 85).openness, 1);
    for (const expression of expressions) {
        const frame = stillFrame(expression);
        assert.equal(frame.moving, false);
        assert.equal(frame.breath, 0);
        assert.deepEqual(frame.gaze, { x: 0, y: 0 });
        assert.deepEqual(frame.pose, poses[expression]);
    }
});
test("petting can restart effects without resetting the selected pose", () => {
    const engine = createAnimation("affection", 0, () => 0.5);
    changeExpression(engine, "affection", 1600, true);
    assert.equal(sampleFrame(engine, 1700).age, 0.1);
    assert.deepEqual(poseAt(engine, 1700), poses.affection);
});
test("offline polling backs off and resets on recovery", () => {
    assert.deepEqual(
        [0, 1, 2, 3, 4, 99].map(pollDelay),
        [2500, 5000, 10000, 20000, 30000, 30000],
    );
});
