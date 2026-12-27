import { useEffect, useRef } from "react";
import type { RefObject } from "react";
import { changeExpression, createAnimation, sampleFrame, stillFrame } from "./faceAnimation";
import type { FaceAnimation } from "./faceAnimation";
import { createDrowsy, drowsyFrame, sampleLids, stillLids } from "./drowsyModel";
import type { DrowsyMode } from "./drowsyModel";
import { renderFace } from "./faceRenderer";
import type { Expression, FaceStyle } from "./faceModel";
import type { SpeechFrame } from "./speechModel";
type Options = {
    expression: Expression;
    initialExpression?: Expression;
    color: string;
    style: FaceStyle;
    motion: boolean;
    reactionId: number;
    drowsy?: DrowsyMode;
    readSpeech?: (now: number) => SpeechFrame;
};
export function useFaceMotion(canvas: RefObject<HTMLCanvasElement | null>, { expression, initialExpression, color, style, motion, reactionId, drowsy, readSpeech }: Options): void {
    const animation = useRef<FaceAnimation | null>(null);
    const previousReaction = useRef(reactionId);
    useEffect(() => {
        const context = canvas.current?.getContext("2d");
        if (!context)
            return;
        const media = window.matchMedia("(prefers-reduced-motion: reduce)");
        const now = performance.now();
        const engine = animation.current ?? createAnimation(initialExpression ?? expression, now);
        animation.current = engine;
        changeExpression(engine, expression, now, previousReaction.current !== reactionId);
        previousReaction.current = reactionId;
        const tired = drowsy ? createDrowsy(drowsy, now) : null;
        let raf = 0;
        let last = -Infinity;
        const enabled = () => motion && !media.matches && !document.hidden;
        const tick = (time: number) => {
            if (!enabled())
                return;
            if (time - last >= 1000 / 60 - 1) {
                const frame = sampleFrame(engine, time);
                renderFace(context, tired ? drowsyFrame(frame, sampleLids(tired, time)) : frame, color, style, readSpeech?.(time));
                last = time;
            }
            raf = window.requestAnimationFrame(tick);
        };
        const refresh = () => {
            window.cancelAnimationFrame(raf);
            if (enabled()) {
                last = -Infinity;
                raf = window.requestAnimationFrame(tick);
            }
            else {
                const frame = stillFrame(expression);
                renderFace(context, drowsy ? drowsyFrame(frame, stillLids(drowsy)) : frame, color, style);
            }
        };
        refresh();
        media.addEventListener("change", refresh);
        document.addEventListener("visibilitychange", refresh);
        return () => {
            window.cancelAnimationFrame(raf);
            media.removeEventListener("change", refresh);
            document.removeEventListener("visibilitychange", refresh);
        };
    }, [canvas, expression, initialExpression, color, style, motion, reactionId, drowsy, readSpeech]);
}
