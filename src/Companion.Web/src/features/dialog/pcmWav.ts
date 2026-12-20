export function encodePcmWav(chunks: Float32Array[], sampleRate: number): ArrayBuffer {
    if (!Number.isFinite(sampleRate) || sampleRate < 8000 || sampleRate > 192000) throw new Error("Invalid rate");
    const length = Math.min(chunks.reduce((sum, chunk) => sum + chunk.length, 0), Math.floor(sampleRate * 15));
    if (!length) throw new Error("Empty audio");
    const input = new Float32Array(length);
    let offset = 0;
    for (const chunk of chunks) {
        const count = Math.min(chunk.length, length - offset);
        input.set(chunk.subarray(0, count), offset);
        offset += count;
        if (offset === length) break;
    }
    const frames = Math.min(240000, Math.floor(length * 16000 / sampleRate));
    if (!frames) throw new Error("Empty audio");
    const output = new ArrayBuffer(44 + frames * 2);
    const view = new DataView(output);
    const tag = (at: number, value: string) => {
        for (let i = 0; i < value.length; i++) view.setUint8(at + i, value.charCodeAt(i));
    };
    tag(0, "RIFF"); view.setUint32(4, 36 + frames * 2, true); tag(8, "WAVE");
    tag(12, "fmt "); view.setUint32(16, 16, true); view.setUint16(20, 1, true);
    view.setUint16(22, 1, true); view.setUint32(24, 16000, true); view.setUint32(28, 32000, true);
    view.setUint16(32, 2, true); view.setUint16(34, 16, true); tag(36, "data");
    view.setUint32(40, frames * 2, true);
    const ratio = sampleRate / 16000;
    for (let i = 0; i < frames; i++) {
        const from = i * ratio;
        const to = Math.min(length, (i + 1) * ratio);
        let value = 0;
        if (ratio >= 1) {
            let weight = 0;
            for (let j = Math.floor(from); j < Math.ceil(to); j++) {
                const part = Math.max(0, Math.min(to, j + 1) - Math.max(from, j));
                const sample = input[j] ?? 0;
                value += (Number.isFinite(sample) ? sample : 0) * part;
                weight += part;
            }
            value = weight ? value / weight : 0;
        } else {
            const j = Math.floor(from);
            const fraction = from - j;
            value = (input[j] || 0) * (1 - fraction) + (input[Math.min(j + 1, length - 1)] || 0) * fraction;
        }
        value = Math.max(-1, Math.min(1, Number.isFinite(value) ? value : 0));
        view.setInt16(44 + i * 2, Math.round(value * (value < 0 ? 32768 : 32767)), true);
    }
    return output;
}
