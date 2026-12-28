import type { Push } from "../device/sceneLink.ts";

// On the screen: right and up are positive, the length is at most 1.
export type Stick = { x: number; y: number };

// Facing the robot, its own left is on the right side of the screen.
export function toRobot({ x, y }: Stick, facing: boolean): Push {
    return { yaw: facing ? x : -x, pitch: y };
}

export function keyPush(keys: ReadonlySet<string>): Stick {
    const x = Number(keys.has("ArrowRight")) - Number(keys.has("ArrowLeft")), y = Number(keys.has("ArrowUp")) - Number(keys.has("ArrowDown"));
    const far = Math.max(1, Math.hypot(x, y));
    return { x: x / far, y: y / far };
}
