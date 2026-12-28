import { defaultColor, isColor } from "../face/faceModel.ts";
import type { FaceStyle } from "../face/faceModel.ts";

// How the face is drawn on every page of Studio. The robot gets the style and the color, not the motion switch.
export type Look = { style: FaceStyle; color: string; motion: boolean };
export const defaultLook: Look = { style: "pixel", color: defaultColor, motion: true };
const key = "companion.look";

export function parseLook(text: string | null): Look {
    if (!text) return defaultLook;
    try {
        const value = JSON.parse(text) as Partial<Record<keyof Look, unknown>> | null;
        const { style, color, motion } = value ?? {};
        return (style === "soft" || style === "pixel") && typeof color === "string" && isColor(color) && typeof motion === "boolean"
            ? { style, color, motion } : defaultLook;
    } catch { return defaultLook; }
}

export function loadLook(): Look {
    try { return parseLook(window.localStorage.getItem(key)); } catch { return defaultLook; }
}

export function saveLook(look: Look): void {
    try { window.localStorage.setItem(key, JSON.stringify(look)); } catch { /* Storage may be blocked. */ }
}
