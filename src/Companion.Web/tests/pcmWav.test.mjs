import test from "node:test";
import assert from "node:assert/strict";
import { encodePcmWav } from "../src/features/dialog/pcmWav.ts";

test("PCM encoding resamples to bounded mono 16 kHz WAV", () => {
    const bytes = encodePcmWav([new Float32Array(48000).fill(0.5)], 48000);
    const view = new DataView(bytes);
    assert.equal(Buffer.from(bytes, 0, 4).toString(), "RIFF");
    assert.equal(view.getUint16(22, true), 1);
    assert.equal(view.getUint32(24, true), 16000);
    assert.equal(view.getUint16(34, true), 16);
    assert.equal(view.getUint32(40, true), 32000);
    assert.equal(view.getInt16(44, true), 16384);
    assert.equal(encodePcmWav([new Float32Array(300000)], 16000).byteLength, 480044);
});

test("PCM encoding rejects empty or invalid rates and clips samples", () => {
    assert.throws(() => encodePcmWav([], 16000));
    assert.throws(() => encodePcmWav([new Float32Array(1)], NaN));
    const view = new DataView(encodePcmWav([Float32Array.of(3, -3, NaN)], 16000));
    assert.equal(view.getInt16(44, true), 32767);
    assert.equal(view.getInt16(46, true), -32768);
    assert.equal(view.getInt16(48, true), 0);
});
