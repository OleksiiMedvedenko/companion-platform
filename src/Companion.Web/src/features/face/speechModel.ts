import { clamp, lerp, matrixDots, sampleContour, containsPoint, transformContour } from "./faceModel.ts";
import type { Contour, FacePose, Point } from "./faceModel.ts";

export type SpeechShape = "wide" | "round" | "small" | "closed";
export type SpeechFrame = { openness: number; shape: SpeechShape; spread?: number; asymmetry?: number };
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

export type Articulation = {
    openness: number;
    spread: number;
    asymmetry: number;
    remainingMs: number;
    variation: number;
    skew: number;
};

export function initialArticulation(): Articulation {
    return { openness: 0, spread: 0.65, asymmetry: 0, remainingMs: 0, variation: 0, skew: 0 };
}

export function advanceArticulation(
    previous: Articulation,
    samples: Float32Array,
    elapsedMs: number,
    random: () => number = Math.random,
): Articulation {
    const dt = clamp(Number.isFinite(elapsedMs) ? elapsedMs : 0, 0, 100);
    const level = speechLevel(samples);
    const openness = smoothSpeech(previous.openness, level, dt);
    if (level === 0 && openness < 0.075) return initialArticulation();
    let crossings = 0;
    for (let i = 1; i < samples.length; i++) {
        const a = samples[i - 1]!;
        const b = samples[i]!;
        if (Number.isFinite(a) && Number.isFinite(b) && (a < 0) !== (b < 0)) crossings++;
    }
    let remainingMs = previous.remainingMs - dt;
    let { variation, skew } = previous;
    if (remainingMs <= 0 && level > 0) {
        remainingMs = 95 + clamp(random()) * 145;
        variation = (clamp(random()) - 0.5) * 0.32;
        skew = (clamp(random()) - 0.5) * 0.24;
    }
    const activity = clamp(crossings / Math.max(1, samples.length - 1) * 9);
    const targetSpread = clamp(0.38 + activity * 0.48 + variation, 0.15, 0.95);
    const blend = 1 - Math.exp(-dt / 75);
    return {
        openness,
        spread: lerp(previous.spread, targetSpread, blend),
        asymmetry: lerp(previous.asymmetry, skew, blend),
        remainingMs,
        variation,
        skew,
    };
}

export function articulationFrame(state: Articulation): SpeechFrame {
    if (state.openness < 0.075) return silentSpeech;
    return { openness: state.openness, shape: "wide", spread: state.spread, asymmetry: state.asymmetry };
}

export function speechExpressionBend(pose: FacePose): number {
    const mouth = pose.mouth;
    const corner = mouth[0]?.[1] ?? 0;
    const top = mouth[3]?.[1] ?? 0;
    const bottom = mouth[9]?.[1] ?? 0;
    return clamp(((top + bottom) / 2 - corner - 6) / 5.5, -1, 1) * 3;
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
    const spread = frame.spread === undefined ? undefined : clamp(frame.spread);
    const skew = clamp(frame.asymmetry ?? 0, -0.15, 0.15);
    const variedRx = spread === undefined ? rx : lerp(14, 27, spread) * (0.9 + level * 0.1);
    const variedRy = spread === undefined ? ry : 6 + lerp(17, 7, spread) * level;
    const outer = oval(variedRx, variedRy, smile).map(([px, py]): Point => [px, py + px * skew]);
    const inner = transformContour(outer, 0, 0, Math.max(0.1, (variedRx - thickness) / variedRx), Math.max(0.1, (variedRy - thickness) / variedRy));
    return { outer: transformContour(outer, x, y), inner: transformContour(inner, x, y) };
}

export function hollowDots(outer: Contour, inner: Contour): Point[] {
    const cavity = sampleContour(inner);
    return matrixDots(outer).filter(([x, y]) => !containsPoint(cavity, x, y));
}
