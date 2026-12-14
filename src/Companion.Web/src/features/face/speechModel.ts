import { clamp, lerp, matrixDots, sampleContour, containsPoint, transformContour } from "./faceModel.ts";
import type { Contour, Point } from "./faceModel.ts";

export type SpeechShape = "wide" | "round" | "small" | "closed";
export type SpeechFrame = { openness: number; shape: SpeechShape };
export const silentSpeech: SpeechFrame = { openness: 0, shape: "closed" };

export function speechLevel(samples: Float32Array): number {
    if (!samples.length) return 0;
    let energy = 0;
    for (const sample of samples) {
        if (Number.isFinite(sample)) energy += sample * sample;
    }
    const rms = Math.sqrt(energy / samples.length);
    return clamp((rms - 0.012) / 0.16);
}

export function smoothSpeech(previous: number, target: number, elapsedMs: number): number {
    const duration = target > previous ? 38 : 82;
    return lerp(previous, target, 1 - Math.exp(-Math.max(0, elapsedMs) / duration));
}

function oval(rx: number, ry: number, smile: number): Contour {
    return [
        [-rx, -smile], [-rx, -ry * 0.72], [-rx * 0.58, -ry], [0, -ry],
        [rx * 0.58, -ry], [rx, -ry * 0.72], [rx, -smile],
        [rx, ry * 0.72], [rx * 0.58, ry], [0, ry],
        [-rx * 0.58, ry], [-rx, ry * 0.72], [-rx, -smile],
    ];
}

export function speechContours(frame: SpeechFrame, x: number, y: number, smile = 0, thickness = 5): { outer: Contour; inner: Contour } | null {
    if (!Number.isFinite(frame.openness) || frame.openness < 0.075 || frame.shape === "closed") return null;
    const level = clamp(frame.openness);
    const width = frame.shape === "wide" ? 23 : frame.shape === "round" ? 15 : 12;
    const height = frame.shape === "small" ? 10 : 18;
    const rx = width * (0.8 + level * 0.2);
    const ry = 6 + height * level;
    const outer = oval(rx, ry, smile);
    const inner = transformContour(outer, 0, 0, Math.max(0.1, (rx - thickness) / rx), Math.max(0.1, (ry - thickness) / ry));
    return { outer: transformContour(outer, x, y), inner: transformContour(inner, x, y) };
}

export function hollowDots(outer: Contour, inner: Contour): Point[] {
    const cavity = sampleContour(inner);
    return matrixDots(outer).filter(([x, y]) => !containsPoint(cavity, x, y));
}
