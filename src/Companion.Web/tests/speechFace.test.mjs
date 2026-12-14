import { test } from "node:test";
import assert from "node:assert/strict";
import { containsPoint, sampleContour } from "../src/features/face/faceModel.ts";
import { advanceArticulation, articulationFrame, initialArticulation, hollowDots, silentSpeech, smoothSpeech, speechContours, speechLevel } from "../src/features/face/speechModel.ts";
import { sampleTear } from "../src/features/face/tearAnimation.ts";

test("silence and invalid samples do not open the mouth", () => {
    assert.equal(speechLevel(new Float32Array(512)), 0);
    assert.equal(speechLevel(new Float32Array([NaN, Infinity])), 0);
    assert.equal(speechContours(silentSpeech, 160, 159), null);
    assert.equal(speechContours({ openness: NaN, shape: "wide" }, 160, 159), null);
});
test("real waveform energy maps monotonically to bounded mouth opening", () => {
    const level = (n) => speechLevel(new Float32Array(512).fill(n));
    assert.ok(level(0.05) > 0);
    assert.ok(level(0.12) > level(0.05));
    assert.equal(level(1), 1);
});
test("speech envelope attacks quickly and releases gradually", () => {
    const opened = smoothSpeech(0, 1, 38);
    assert.ok(opened > 0.6 && opened < 0.7);
    assert.ok(smoothSpeech(1, 0, 38) > 0.6);
    assert.equal(smoothSpeech(0.5, 1, 0), 0.5);
    assert.ok(smoothSpeech(1, 0, 500) < 0.01);
});
test("open mouth contours have a genuine center cavity in both styles", () => {
    for (const shape of ["wide", "round", "small"]) {
        for (const openness of [0.1, 0.4, 1]) {
            for (const thickness of [5, 7]) {
                const { outer, inner } = speechContours({ shape, openness }, 160, 159, 3, thickness);
                assert.equal(outer.length, 13);
                assert.equal(inner.length, 13);
                assert.ok(containsPoint(sampleContour(inner), 160, 159));
                const points = hollowDots(outer, inner);
                assert.ok(points.length > 0);
                assert.ok(points.every(([x, y]) => !containsPoint(sampleContour(inner), x, y)));
            }
        }
    }
});
test("tear grows, accelerates and reaches the water surface", () => {
    assert.equal(sampleTear(0).opacity, 0);
    assert.ok(sampleTear(0.5).size > sampleTear(0.1).size);
    const a = sampleTear(0.7), b = sampleTear(1), c = sampleTear(1.3);
    assert.ok(c.y - b.y > b.y - a.y);
    assert.equal(sampleTear(1.65).y, 220);
    assert.equal(sampleTear(1.65).size, 0);
});
test("impact starts fading ripples and the cycle resets without a stuck marker", () => {
    assert.equal(sampleTear(1).ripple, null);
    assert.equal(sampleTear(1.65).ripple, 0);
    assert.ok(sampleTear(2.2).ripple > 0.4);
    assert.equal(sampleTear(2.9).ripple, null);
    assert.equal(sampleTear(3.2).opacity, 0);
    assert.equal(sampleTear(9, 0, 0, false).ripple, null);
});

test("articulation varies at equal energy with different waveform activity", () => {
    const low = new Float32Array(512).fill(0.12);
    const high = Float32Array.from(low, (value, index) => index % 2 ? value : -value);
    let a = initialArticulation();
    let b = initialArticulation();
    for (let i = 0; i < 30; i++) {
        a = advanceArticulation(a, low, 16, () => 0.5);
        b = advanceArticulation(b, high, 16, () => 0.5);
    }
    assert.equal(a.openness, b.openness);
    assert.ok(b.spread - a.spread > 0.3);
    const first = speechContours(articulationFrame(a), 160, 159);
    const second = speechContours(articulationFrame(b), 160, 159);
    assert.notDeepEqual(first.outer, second.outer);
});
test("sampled variation is smoothed and silence resets articulation", () => {
    const voiced = new Float32Array(512).fill(0.12);
    const silence = new Float32Array(512);
    let state = advanceArticulation(initialArticulation(), voiced, 16, () => 1);
    assert.ok(state.asymmetry > 0 && state.asymmetry < 0.12);
    assert.ok(state.remainingMs >= 95 && state.remainingMs <= 240);
    for (let i = 0; i < 30; i++) state = advanceArticulation(state, silence, 16, () => { throw new Error("Silence cannot sample variation"); });
    assert.deepEqual(state, initialArticulation());
    assert.deepEqual(articulationFrame(state), silentSpeech);
});
test("varied mouths retain a dark center and visible matrix outline", () => {
    for (const spread of [0.15, 0.5, 0.95]) {
        for (const openness of [0.1, 0.5, 1]) {
            for (const asymmetry of [-0.12, 0.12]) {
                const { outer, inner } = speechContours({ shape: "wide", spread, openness, asymmetry }, 160, 159, 0, 7);
                assert.ok(containsPoint(sampleContour(inner), 160, 159));
                assert.ok(hollowDots(outer, inner).length > 0);
            }
        }
    }
});
test("tear changes from attached to detached and stretches during its fall", () => {
    assert.equal(sampleTear(0.5).attached, true);
    assert.equal(sampleTear(0.9).attached, false);
    assert.ok(sampleTear(1.5).stretch > sampleTear(0.9).stretch);
    assert.equal(sampleTear(1.65).ripple, 0);
});
