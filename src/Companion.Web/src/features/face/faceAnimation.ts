import type { Expression, FacePose, Gaze, RandomSource } from "./faceModel.ts";
import {
  blendPose,
  centeredGaze,
  clamp,
  ease,
  lerp,
  poses,
  randomDelay,
  randomGaze,
} from "./faceModel.ts";

export type FaceFrame = {
    expression: Expression;
    pose: FacePose;
    gaze: Gaze;
    openness: number;
    breath: number;
    age: number;
    moving: boolean;
};
export type FaceAnimation = {
    expression: Expression;
    from: FacePose;
    changedAt: number;
    effectAt: number;
    nextBlink: number;
    blinkDuration: number;
    doubleBlink: boolean;
    nextGaze: number;
    gazeHold: number;
    gazeTarget: Gaze;
    phase: number;
    random: RandomSource;
};
export function createAnimation(
    expression: Expression,
    now: number,
    random: RandomSource = Math.random,
): FaceAnimation {
    return {
        expression,
        from: poses[expression],
        changedAt: now - 400,
        effectAt: now,
        nextBlink: now + randomDelay(1800, 6500, random),
        blinkDuration: randomDelay(170, 240, random),
        doubleBlink: random() < 0.18,
        nextGaze: now + randomDelay(1300, 4200, random),
        gazeHold: randomDelay(450, 1600, random),
        gazeTarget: randomGaze(random),
        phase: random() * Math.PI * 2,
        random,
    };
}
export function poseAt(animation: FaceAnimation, now: number): FacePose {
    return blendPose(
        animation.from,
        poses[animation.expression],
        ease((now - animation.changedAt) / 360),
    );
}
export function changeExpression(
    animation: FaceAnimation,
    expression: Expression,
    now: number,
    restartEffect = false,
): void {
    if (animation.expression !== expression) {
        animation.from = poseAt(animation, now);
        animation.expression = expression;
        animation.changedAt = now;
        animation.effectAt = now;
    } else if (restartEffect) animation.effectAt = now;
}
export function blinkOpenness(elapsed: number, duration: number): number {
    if (elapsed < 0 || elapsed >= duration) return 1;
    const t = elapsed / duration;
    return t < 0.42
        ? lerp(1, 0.1, ease(t / 0.42))
        : lerp(0.1, 1, ease((t - 0.42) / 0.58));
}
export function gazeEnvelope(elapsed: number, hold: number): number {
    if (elapsed < 0) return 0;
    if (elapsed < 220) return ease(elapsed / 220);
    if (elapsed < 220 + hold) return 1;
    return 1 - ease((elapsed - 220 - hold) / 380);
}
export function stillFrame(expression: Expression): FaceFrame {
    return {
        expression,
        pose: poses[expression],
        gaze: centeredGaze,
        openness: 1,
        breath: 0,
        age: 0.65,
        moving: false,
    };
}
export function sampleFrame(animation: FaceAnimation, now: number): FaceFrame {
    const blinkWindow = animation.doubleBlink
        ? animation.blinkDuration * 2 + 95
        : animation.blinkDuration;
    if (now >= animation.nextBlink + blinkWindow) {
        animation.nextBlink = now + randomDelay(1800, 7400, animation.random);
        animation.blinkDuration = randomDelay(170, 240, animation.random);
        animation.doubleBlink = animation.random() < 0.18;
    }
    let elapsed = now - animation.nextBlink;
    if (animation.doubleBlink && elapsed >= animation.blinkDuration + 95)
        elapsed -= animation.blinkDuration + 95;
    const openness =
        animation.expression === "sleepy"
            ? 1
            : blinkOpenness(elapsed, animation.blinkDuration);
    if (now >= animation.nextGaze + animation.gazeHold + 600) {
        animation.nextGaze = now + randomDelay(1800, 7000, animation.random);
        animation.gazeHold = randomDelay(450, 1600, animation.random);
        animation.gazeTarget = randomGaze(animation.random);
    }
    const amount = gazeEnvelope(now - animation.nextGaze, animation.gazeHold);
    const seconds = now / 1000;
    const rest = animation.expression === "sleepy" ? 0.25 : 1;
    const thinking = animation.expression === "thinking" ? -4 : 0;
    const gaze = {
        x: clamp(
            (amount * animation.gazeTarget.x +
                Math.sin(seconds * 1.6 + animation.phase) * 1.4) *
                rest,
            -12,
            12,
        ),
        y: clamp(
            (amount * animation.gazeTarget.y +
                Math.sin(seconds * 1.12 + animation.phase) * 0.8) *
                rest +
                thinking,
            -6,
            6,
        ),
    };
    return {
        expression: animation.expression,
        pose: poseAt(animation, now),
        gaze,
        openness,
        breath: Math.sin(seconds * 1.65 + animation.phase),
        age: Math.max(0, (now - animation.effectAt) / 1000),
        moving: true,
    };
}
