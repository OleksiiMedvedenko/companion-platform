import { test } from "node:test";
import assert from "node:assert/strict";
import { VoiceMotion } from "../src/features/face/voiceMotion.ts";
import { blendPose, poses } from "../src/features/face/faceModel.ts";
import { speechExpressionBend } from "../src/features/face/speechModel.ts";

test("voice motion follows start, boundaries, pauses and end", () => {
    const motion = new VoiceMotion();
    assert.equal(motion.sample(0).openness, 0);
    motion.start("Привіт!  Так", 10);
    assert.ok(motion.sample(50).openness > 0);
    motion.boundary(7, 60);
    motion.sample(100);
    assert.ok(motion.sample(160).openness < 0.075);
    motion.boundary(9, 170);
    assert.ok(motion.sample(220).openness > 0);
    motion.end();
    for (let now = 240; now <= 800; now += 20) motion.sample(now);
    assert.equal(motion.sample(820).openness, 0);
    motion.reset();
    assert.equal(motion.sample(840).openness, 0);
});

test("speech expression bend follows blended poses", () => {
    const neutral = speechExpressionBend(poses.neutral);
    const happy = speechExpressionBend(poses.happy);
    const middle = speechExpressionBend(blendPose(poses.neutral, poses.happy, 0.5));
    assert.ok(happy > middle && middle > neutral);
    assert.ok(speechExpressionBend(poses.sad) < neutral);
});
