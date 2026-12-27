import { useRef } from "react";
import { display } from "./faceModel";
import type { Expression, FaceStyle } from "./faceModel";
import type { DrowsyMode } from "./drowsyModel";
import { useFaceMotion } from "./useFaceMotion";
import styles from "./RobotFace.module.css";
import type { SpeechFrame } from "./speechModel";

type Props = {
    expression: Expression;
    initialExpression?: Expression;
    color: string;
    style: FaceStyle;
    motion: boolean;
    label: string;
    reactionId?: number;
    drowsy?: DrowsyMode;
    readSpeech?: (now: number) => SpeechFrame;
};

export function RobotFace({
    expression,
    initialExpression,
    color,
    style,
    motion,
    label,
    reactionId = 0,
    drowsy,
    readSpeech,
}: Props) {
    const canvas = useRef<HTMLCanvasElement>(null);
    useFaceMotion(canvas, {
        expression,
        initialExpression,
        color,
        style,
        motion,
        reactionId,
        drowsy,
        readSpeech,
    });
    return (
        <canvas
            ref={canvas}
            className={styles.face}
            width={display.width * 2}
            height={display.height * 2}
            role="img"
            aria-label={label}
        >
            {label}
        </canvas>
    );
}
