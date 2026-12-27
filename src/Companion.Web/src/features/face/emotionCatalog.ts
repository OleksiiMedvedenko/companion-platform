import { drowsyModes } from "./drowsyModel.ts";
import type { DrowsyMode } from "./drowsyModel.ts";
import type { Expression } from "./faceModel.ts";

export type Emotion = Expression | DrowsyMode;
// self: Companion shows it by itself. button: only when somebody presses it.
export const emotions: Record<"self" | "button", readonly Emotion[]> = {
    self: ["neutral", "happy", "affection", "curious", "drowsy", "peek", "sleepy"],
    button: ["sad", "angry", "surprised", "shy", "wink", "skeptical", "thinking"],
};
export const planned = ["calmSad", "annoyed"] as const;

// The contract has no command for the faces of falling asleep.
export function isSendable(emotion: Emotion): emotion is Expression {
    return !drowsyModes.some((mode) => mode === emotion);
}
