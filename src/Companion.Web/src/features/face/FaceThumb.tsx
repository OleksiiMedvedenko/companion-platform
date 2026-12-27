import { useId } from "react";
import { blendPose, contourPath, display, poses, transformContour } from "./faceModel";
import type { FacePose, FaceStyle } from "./faceModel";
import type { Emotion } from "./emotionCatalog";

function poseOf(emotion: Emotion): FacePose {
    if (emotion === "drowsy") return blendPose(poses.neutral, poses.sleepy, .6);
    if (emotion === "peek") return { ...poses.sleepy, left: poses.neutral.left };
    return poses[emotion];
}

export function FaceThumb({ emotion, color, style }: { emotion: Emotion; color: string; style: FaceStyle }) {
    const dots = useId();
    const { left, right, mouth } = poseOf(emotion);
    const path = [transformContour(left, 101, 99), transformContour(right, 219, 99), transformContour(mouth, 160, 159)]
        .map(contourPath).join(" ");
    return (
        <svg className="face-thumb" viewBox={`0 0 ${display.width} ${display.height}`} aria-hidden="true">
            <defs>
                <pattern id={dots} width={display.dotPitch} height={display.dotPitch} patternUnits="userSpaceOnUse">
                    <circle cx={display.dotPitch / 2} cy={display.dotPitch / 2} r={display.dotRadius} fill={color} />
                </pattern>
            </defs>
            <path d={path} fill={style === "pixel" ? `url(#${dots})` : color} />
        </svg>
    );
}
