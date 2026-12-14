import { clamp, ease } from "./faceModel.ts";

export type TearFrame = { x: number; y: number; size: number; opacity: number; ripple: number | null; stretch: number; attached: boolean };

export function sampleTear(age: number, gazeX = 0, gazeY = 0, moving = true): TearFrame {
    const time = moving ? Math.max(0, age) % 3.2 : 0.65;
    const x = 243 + gazeX * 0.6;
    const y = 137 + gazeY;
    const surface = 220;
    if (time < 0.65) {
        const growth = ease(time / 0.65);
        return { x, y, size: 2 + growth * 5, opacity: growth, ripple: null, stretch: 1.15, attached: true };
    }
    if (time < 1.65) {
        const fall = (time - 0.65) / 1;
        return { x: x + fall * 3, y: y + (surface - y - 5) * fall * fall, size: 7 - fall * 2, opacity: 1, ripple: null, stretch: 1 + fall * 0.38, attached: false };
    }
    const ripple = clamp((time - 1.65) / 1.1);
    return { x: x + 3, y: surface, size: 0, opacity: 0, ripple: ripple < 1 ? ripple : null, stretch: 1, attached: false };
}
