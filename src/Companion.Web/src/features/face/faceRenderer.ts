import type { FaceFrame } from "./faceAnimation.ts";
import type { Contour, FaceStyle, Point } from "./faceModel.ts";
import {
  clamp,
  defaultColor,
  display,
  isColor,
  matrixDots,
  transformContour,
} from "./faceModel.ts";

type Context = CanvasRenderingContext2D;
const pink = "#ff99c6";
const red = "#ff6178";
const background = "#050911";
const glyphs = {
    heart: ["0110110", "1111111", "1111111", "0111110", "0011100", "0001000"],
    tear: ["00100", "00100", "01110", "01110", "11111", "11111", "01110"],
    bang: ["11", "11", "11", "11", "00", "11"],
    z: ["11111", "00010", "00100", "01000", "11111"],
    anger: ["0100010", "0110110", "0000000", "1100011", "0100010", "1000001"],
    blush: ["10101", "10101"],
} as const;
function path(ctx: Context, shape: Contour): void {
    ctx.beginPath();
    ctx.moveTo(...shape[0]!);
    for (let i = 1; i < shape.length; i += 3)
        ctx.bezierCurveTo(...shape[i]!, ...shape[i + 1]!, ...shape[i + 2]!);
    ctx.closePath();
}
function dot(
    ctx: Context,
    x: number,
    y: number,
    radius: number = display.dotRadius,
): void {
    ctx.moveTo(x + radius, y);
    ctx.arc(x, y, radius, 0, Math.PI * 2);
}
function dots(
    ctx: Context,
    points: readonly Point[],
    color: string | CanvasGradient,
    radius: number = display.dotRadius,
): void {
    ctx.beginPath();
    for (const [x, y] of points) dot(ctx, x, y, radius);
    ctx.fillStyle = color;
    ctx.fill();
}
function tint(color: string, towards: string, ratio: number): string {
    const rgb = (hex: string) =>
        [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16));
    const end = rgb(towards);
    return `#${rgb(color)
        .map((v, i) =>
            Math.round(v + (end[i]! - v) * ratio)
                .toString(16)
                .padStart(2, "0"),
        )
        .join("")}`;
}
function faceGradient(ctx: Context, color: string): CanvasGradient {
    const gradient = ctx.createLinearGradient(0, 56, 0, 179);
    gradient.addColorStop(0, tint(color, "#ffffff", 0.46));
    gradient.addColorStop(0.48, color);
    gradient.addColorStop(1, tint(color, "#2545b0", 0.32));
    return gradient;
}
function fillContour(
    ctx: Context,
    shape: Contour,
    style: FaceStyle,
    color: string,
    fill: CanvasGradient,
): void {
    ctx.save();
    if (style === "pixel") dots(ctx, matrixDots(shape), fill);
    else {
        path(ctx, shape);
        ctx.shadowColor = color;
        ctx.shadowBlur = 9;
        ctx.fillStyle = fill;
        ctx.fill();
        ctx.shadowBlur = 0;
        ctx.strokeStyle = tint(color, "#ffffff", 0.2);
        ctx.lineWidth = 0.55;
        ctx.stroke();
    }
    ctx.restore();
}
function bitmap(
    ctx: Context,
    name: keyof typeof glyphs,
    x: number,
    y: number,
    color: string,
    pitch = 4,
): void {
    const rows = glyphs[name];
    const points: Point[] = [];
    rows.forEach((row, i) =>
        Array.from(row).forEach((value, j) => {
            if (value === "1")
                points.push([
                    x + (j - (row.length - 1) / 2) * pitch,
                    y + (i - (rows.length - 1) / 2) * pitch,
                ]);
        }),
    );
    dots(ctx, points, color, pitch * 0.37);
}
function heart(
    ctx: Context,
    x: number,
    y: number,
    size: number,
    style: FaceStyle,
): void {
    if (style === "pixel") {
        bitmap(ctx, "heart", x, y, pink, Math.max(3.5, size / 3.5));
        return;
    }
    ctx.save();
    ctx.translate(x, y);
    ctx.scale(size / 16, size / 16);
    ctx.beginPath();
    ctx.moveTo(0, 12);
    ctx.bezierCurveTo(-6, 6, -19, -1, -14, -10);
    ctx.bezierCurveTo(-11, -16, -3, -15, 0, -8);
    ctx.bezierCurveTo(3, -15, 11, -16, 14, -10);
    ctx.bezierCurveTo(19, -1, 6, 6, 0, 12);
    ctx.closePath();
    const gradient = ctx.createLinearGradient(0, -14, 0, 12);
    gradient.addColorStop(0, "#ffd2e6");
    gradient.addColorStop(1, "#ff76b5");
    ctx.fillStyle = gradient;
    ctx.shadowColor = pink;
    ctx.shadowBlur = 8;
    ctx.fill();
    ctx.restore();
}
function droplet(
    ctx: Context,
    x: number,
    y: number,
    size: number,
    color: string,
    style: FaceStyle,
): void {
    if (style === "pixel") {
        bitmap(ctx, "tear", x, y, color, Math.max(3, size / 4));
        return;
    }
    ctx.save();
    ctx.translate(x, y);
    ctx.scale(size / 9, size / 9);
    ctx.beginPath();
    ctx.moveTo(0, -12);
    ctx.bezierCurveTo(-2, -4, -10, 2, -8, 8);
    ctx.bezierCurveTo(-6, 15, 6, 15, 8, 8);
    ctx.bezierCurveTo(10, 2, 2, -4, 0, -12);
    ctx.closePath();
    const gradient = ctx.createLinearGradient(-7, -9, 8, 13);
    gradient.addColorStop(0, "#e1faff");
    gradient.addColorStop(0.42, color);
    gradient.addColorStop(1, "#286ac8");
    ctx.fillStyle = gradient;
    ctx.fill();
    ctx.beginPath();
    ctx.ellipse(-3, 3, 1.7, 4, 0.25, 0, Math.PI * 2);
    ctx.fillStyle = "#e8ffffb0";
    ctx.fill();
    ctx.restore();
}
function blush(ctx: Context, x: number, y: number, style: FaceStyle): void {
    if (style === "pixel") {
        bitmap(ctx, "blush", x, y, pink, 4);
        return;
    }
    const gradient = ctx.createRadialGradient(x, y, 0, x, y, 18);
    gradient.addColorStop(0, "#ff80b58f");
    gradient.addColorStop(1, "#ff80b500");
    ctx.fillStyle = gradient;
    ctx.fillRect(x - 18, y - 18, 36, 36);
    ctx.strokeStyle = "#ffc1d6b8";
    ctx.lineWidth = 2.8;
    ctx.lineCap = "round";
    ctx.beginPath();
    for (const dx of [-8, 0, 8]) {
        ctx.moveTo(x + dx - 2, y + 3);
        ctx.lineTo(x + dx + 2, y - 3);
    }
    ctx.stroke();
}
function bang(
    ctx: Context,
    x: number,
    y: number,
    size: number,
    color: string,
    style: FaceStyle,
): void {
    if (style === "pixel") {
        bitmap(ctx, "bang", x, y, color, Math.max(3, size / 6));
        return;
    }
    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(0.14);
    ctx.lineCap = "round";
    ctx.strokeStyle = color;
    ctx.lineWidth = size * 0.2;
    ctx.beginPath();
    ctx.moveTo(0, -size * 0.4);
    ctx.lineTo(0, size * 0.11);
    ctx.stroke();
    dots(ctx, [[0, size * 0.36]], color, size * 0.105);
    ctx.restore();
}
function anger(
    ctx: Context,
    x: number,
    y: number,
    scale: number,
    style: FaceStyle,
): void {
    if (style === "pixel") {
        bitmap(ctx, "anger", x, y, red, 4 * scale);
        return;
    }
    ctx.save();
    ctx.translate(x, y);
    ctx.scale(scale, scale);
    ctx.lineWidth = 4;
    ctx.lineJoin = "round";
    ctx.lineCap = "round";
    ctx.strokeStyle = red;
    ctx.shadowColor = red;
    ctx.shadowBlur = 5;
    ctx.beginPath();
    ctx.moveTo(-14, -14);
    ctx.quadraticCurveTo(-5, -6, -5, -2);
    ctx.lineTo(-16, 4);
    ctx.moveTo(2, -16);
    ctx.quadraticCurveTo(5, -5, 9, -7);
    ctx.lineTo(17, -10);
    ctx.moveTo(15, 0);
    ctx.quadraticCurveTo(4, 3, 7, 9);
    ctx.lineTo(12, 17);
    ctx.moveTo(-13, 15);
    ctx.quadraticCurveTo(-3, 4, 0, 9);
    ctx.lineTo(4, 16);
    ctx.stroke();
    ctx.restore();
}
function sleepGlyph(
    ctx: Context,
    x: number,
    y: number,
    size: number,
    color: string,
    style: FaceStyle,
): void {
    if (style === "pixel") {
        bitmap(ctx, "z", x, y, color, Math.max(3, size / 5));
        return;
    }
    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(-0.16);
    ctx.strokeStyle = color;
    ctx.lineCap = "round";
    ctx.lineJoin = "round";
    ctx.lineWidth = size * 0.15;
    ctx.beginPath();
    ctx.moveTo(-size * 0.32, -size * 0.4);
    ctx.lineTo(size * 0.32, -size * 0.4);
    ctx.lineTo(-size * 0.32, size * 0.4);
    ctx.lineTo(size * 0.32, size * 0.4);
    ctx.stroke();
    ctx.restore();
}
function effects(
    ctx: Context,
    frame: FaceFrame,
    color: string,
    style: FaceStyle,
): void {
    const { expression, age, moving, gaze } = frame;
    const time = moving ? age : 0.65;
    const pulse = moving ? Math.sin(time * 5) : 0;
    if (
        expression === "happy" ||
        expression === "affection" ||
        expression === "shy"
    ) {
        blush(ctx, 71 + gaze.x * 0.4, 136 + gaze.y, style);
        blush(ctx, 249 + gaze.x * 0.4, 136 + gaze.y, style);
    }
    if (expression === "affection") {
        for (const [x, y, size, offset] of [
            [48, 47, 12, 0],
            [160, 37, 10, 0.45],
            [270, 47, 16, 0.95],
        ] as const) {
            const p = moving ? ((time + offset) % 2.3) / 2.3 : 0.5;
            ctx.save();
            ctx.globalAlpha = moving
                ? Math.min(1, p * 6 + 0.2, (1 - p) * 5)
                : 1;
            heart(
                ctx,
                x + (moving ? Math.sin(p * 4 + offset) * 4 : 0),
                y - p * 19,
                size * (0.88 + Math.sin(p * Math.PI) * 0.19),
                style,
            );
            ctx.restore();
        }
    }
    if (expression === "sad") {
        const p = moving ? (time % 2.6) / 2.6 : 0.4;
        const grow = clamp(p / 0.23);
        const fall = clamp((p - 0.23) / 0.77);
        ctx.save();
        ctx.globalAlpha = moving ? Math.min(1, (1 - p) * 8, grow + 0.15) : 1;
        droplet(
            ctx,
            243 + gaze.x * 0.6 + fall * 3,
            137 + gaze.y + fall * fall * 70,
            5 + grow * 4,
            tint(color, "#c6efff", 0.35),
            style,
        );
        ctx.restore();
    }
    if (expression === "angry") anger(ctx, 277, 36, 1 + pulse * 0.1, style);
    if (expression === "surprised") {
        ctx.save();
        ctx.globalAlpha = moving ? 0.72 + (0.28 * (pulse + 1)) / 2 : 1;
        bang(ctx, 270, 40 - pulse * 2, 25 + pulse * 2, "#ffd68c", style);
        bang(ctx, 289, 33 + pulse * 2, 16, "#ffd68c", style);
        ctx.restore();
    }
    if (expression === "sleepy") {
        for (const [i, offset] of [0, 0.35, 0.7].entries()) {
            const p = moving ? (time / 3 + offset) % 1 : 0.25 + i * 0.24;
            ctx.save();
            ctx.globalAlpha = moving
                ? 0.16 + 0.84 * Math.sin(p * Math.PI)
                : 0.85;
            sleepGlyph(
                ctx,
                226 + p * 64,
                55 - p * 35,
                10 + p * 13,
                tint(color, "#ffffff", 0.22),
                style,
            );
            ctx.restore();
        }
    }
    if (expression === "thinking") {
        for (let i = 0; i < 3; i++) {
            ctx.save();
            ctx.globalAlpha = moving
                ? 0.25 + 0.75 * (0.5 + 0.5 * Math.sin(time * 5 - i * 1.6))
                : 0.85;
            dots(
                ctx,
                [[145 + i * 15, 34]],
                color,
                style === "pixel" ? 2.25 : 3.4,
            );
            ctx.restore();
        }
    }
}
export function renderFace(
    ctx: Context,
    frame: FaceFrame,
    requestedColor: string,
    style: FaceStyle,
): void {
    const color = isColor(requestedColor) ? requestedColor : defaultColor;
    ctx.save();
    ctx.setTransform(
        ctx.canvas.width / display.width,
        0,
        0,
        ctx.canvas.height / display.height,
        0,
        0,
    );
    ctx.fillStyle = background;
    ctx.fillRect(0, 0, display.width, display.height);
    if (style === "soft") {
        const vignette = ctx.createRadialGradient(160, 110, 0, 160, 120, 190);
        vignette.addColorStop(0, "#101a29");
        vignette.addColorStop(1, background);
        ctx.fillStyle = vignette;
        ctx.fillRect(0, 0, display.width, display.height);
    }
    const gradient = faceGradient(ctx, color);
    const { pose, gaze, breath, openness, expression } = frame;
    const settle = 1 + breath * 0.022;
    const expressionBounce =
        frame.moving &&
        (expression === "happy" ||
            expression === "affection" ||
            expression === "surprised")
            ? Math.sin(frame.age * 20) * Math.exp(-frame.age * 5) * 4
            : 0;
    const y = 100 + gaze.y + breath * 1.3 - expressionBounce;
    const eyeOpen = style === "pixel" ? Math.max(0.19, openness) : openness;
    fillContour(
        ctx,
        transformContour(pose.left, 101 + gaze.x, y, settle, eyeOpen * settle),
        style,
        color,
        gradient,
    );
    fillContour(
        ctx,
        transformContour(pose.right, 219 + gaze.x, y, settle, eyeOpen * settle),
        style,
        color,
        gradient,
    );
    fillContour(
        ctx,
        transformContour(
            pose.mouth,
            160 + gaze.x * 0.4,
            159 + gaze.y * 0.55 + breath * 0.7 - expressionBounce * 0.4,
            1 + breath * 0.025,
            1,
        ),
        style,
        color,
        gradient,
    );
    effects(ctx, frame, color, style);
    ctx.restore();
}
