import type { FaceFrame } from "./faceAnimation.ts";
import type { RandomSource } from "./faceModel.ts";
import { blendContour, clamp, ease, lerp, poses, randomDelay } from "./faceModel.ts";

// Same rules as firmware/h3-stable/Drowsy.hpp. The robot shows these faces by itself, the PC cannot send them.
export const drowsyModes = ["drowsy", "peek"] as const;
export type DrowsyMode = (typeof drowsyModes)[number];
export type Lids = { left: number; right: number }; // 0 open, 1 asleep
type Scene = "heavy" | "shut" | "peek" | "open";
export type Drowsy = {
    mode: DrowsyMode;
    scene: Scene;
    next: Scene;
    from: Lids;
    to: Lids;
    since: number;
    moveMs: number;
    holdMs: number;
    random: RandomSource;
};
const open: Lids = { left: 0, right: 0 };
const heavy: Lids = { left: 0.55, right: 0.65 };
const shut: Lids = { left: 1, right: 1 };

export function createDrowsy(mode: DrowsyMode, now: number, random: RandomSource = Math.random): Drowsy {
    const drowsy: Drowsy = { mode, scene: "heavy", next: "shut", from: open, to: open, since: now, moveMs: 1, holdMs: 0, random };
    enter(drowsy, mode === "peek" ? "shut" : "heavy", now);
    return drowsy;
}
export function lidsAt(drowsy: Drowsy, now: number): Lids {
    const part = ease((now - drowsy.since) / drowsy.moveMs);
    return { left: lerp(drowsy.from.left, drowsy.to.left, part), right: lerp(drowsy.from.right, drowsy.to.right, part) };
}
function enter(drowsy: Drowsy, scene: Scene, now: number): void {
    const { random, mode } = drowsy;
    drowsy.from = lidsAt(drowsy, now);
    drowsy.since = now;
    drowsy.scene = scene;
    const set = (to: Lids, next: Scene, move: number, least: number, most: number) => {
        drowsy.to = to;
        drowsy.next = next;
        drowsy.moveMs = move;
        drowsy.holdMs = randomDelay(least, most, random);
    };
    if (scene === "heavy") set(heavy, "shut", 3500, 1000, 4000);
    else if (scene === "open") set(open, "heavy", 400, 2000, 6000);
    else if (scene === "peek")
        set(random() < 0.5 ? { left: 0.1, right: 1 } : { left: 1, right: 0.1 }, mode === "peek" || random() < 0.7 ? "shut" : "open", 700, 1500, 3500);
    else {
        const quick = Math.min(drowsy.from.left, drowsy.from.right) < 0.3;
        if (mode === "peek") set(shut, "peek", 1500, 800, 2000);
        else set(shut, random() < 0.5 ? "peek" : "open", quick ? 1500 : 4000, 3000, 7000);
    }
}
export function sampleLids(drowsy: Drowsy, now: number): Lids {
    if (now - drowsy.since >= drowsy.moveMs + drowsy.holdMs) enter(drowsy, drowsy.next, now);
    return lidsAt(drowsy, now);
}
export function stillLids(mode: DrowsyMode): Lids {
    return mode === "peek" ? { left: 0.1, right: 1 } : heavy;
}
export function drowsyFrame(frame: FaceFrame, lids: Lids): FaceFrame {
    const { pose } = frame;
    return {
        ...frame,
        pose: {
            left: blendContour(pose.left, poses.sleepy.left, lids.left),
            right: blendContour(pose.right, poses.sleepy.right, lids.right),
            mouth: blendContour(pose.mouth, poses.sleepy.mouth, (lids.left + lids.right) / 2),
        },
        // A shut eye does not blink.
        openness: lerp(frame.openness, 1, clamp(Math.max(lids.left, lids.right))),
    };
}
