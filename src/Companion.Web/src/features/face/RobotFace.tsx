import { useRef } from "react";
import type { Expression, FaceStyle } from "./faceModel";
import { display } from "./faceModel";
import styles from "./RobotFace.module.css";
import { useFaceMotion } from "./useFaceMotion";

type Props = {
    expression: Expression;
    color: string;
    style: FaceStyle;
    motion: boolean;
    label: string;
    reactionId?: number;
};
export function RobotFace({
    expression,
    color,
    style,
    motion,
    label,
    reactionId = 0,
}: Props) {
    const canvas = useRef<HTMLCanvasElement>(null);
    useFaceMotion(canvas, { expression, color, style, motion, reactionId });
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
