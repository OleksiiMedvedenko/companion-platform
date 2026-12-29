import { blendContour, defaultColor, display, ease, isColor, matrixDots, transformContour } from "./faceModel.ts";
import type { Contour, FaceStyle, Point } from "./faceModel.ts";
import type { FaceFrame } from "./faceAnimation.ts";
import { hollowDots, silentSpeech, speechContours, speechExpressionBend } from "./speechModel.ts";
import type { SpeechFrame } from "./speechModel.ts";
import { sampleTear } from "./tearAnimation.ts";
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
    blush: ["10101", "10101"]
} as const;
function path(ctx: Context, shape: Contour): void {
    ctx.beginPath();
    ctx.moveTo(...shape[0]!);
    for (let i = 1; i < shape.length; i += 3)
        ctx.bezierCurveTo(...shape[i]!, ...shape[i + 1]!, ...shape[i + 2]!);
    ctx.closePath();
}
function dot(ctx: Context, x: number, y: number, radius: number = display.dotRadius): void {
    ctx.moveTo(x + radius, y);
    ctx.arc(x, y, radius, 0, Math.PI * 2);
}
function dots(ctx: Context, points: readonly Point[], color: string | CanvasGradient, radius: number = display.dotRadius): void {
    ctx.beginPath();
    for (const [x, y] of points)
        dot(ctx, x, y, radius);
    ctx.fillStyle = color;
    ctx.fill();
}
function tint(color: string, towards: string, ratio: number): string {
    const rgb = (hex: string) => [1, 3, 5].map(i => parseInt(hex.slice(i, i + 2), 16));
    const end = rgb(towards);
    return `#${rgb(color).map((v, i) => Math.round(v + (end[i]! - v) * ratio).toString(16).padStart(2, "0")).join("")}`;
}
function faceGradient(ctx: Context, color: string): CanvasGradient {
    const gradient = ctx.createLinearGradient(0, 56, 0, 179);
    gradient.addColorStop(0, tint(color, "#ffffff", .46));
    gradient.addColorStop(.48, color);
    gradient.addColorStop(1, tint(color, "#2545b0", .32));
    return gradient;
}
function fillContour(ctx: Context, shape: Contour, style: FaceStyle, color: string, fill: CanvasGradient): void {
    ctx.save();
    if (style === "pixel")
        dots(ctx, matrixDots(shape), fill);
    else {
        path(ctx, shape);
        ctx.shadowColor = color;
        ctx.shadowBlur = 9;
        ctx.fillStyle = fill;
        ctx.fill();
        ctx.shadowBlur = 0;
        ctx.strokeStyle = tint(color, "#ffffff", .2);
        ctx.lineWidth = .55;
        ctx.stroke();
    }
    ctx.restore();
}
function bitmap(ctx: Context, name: keyof typeof glyphs, x: number, y: number, color: string, pitch = 4): void {
    const rows = glyphs[name];
    const points: Point[] = [];
    rows.forEach((row, i) => Array.from(row).forEach((value, j) => {
        if (value === "1")
            points.push([x + (j - (row.length - 1) / 2) * pitch, y + (i - (rows.length - 1) / 2) * pitch]);
    }));
    dots(ctx, points, color, pitch * .37);
}
function heart(ctx: Context, x: number, y: number, size: number, style: FaceStyle): void {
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
function droplet(ctx: Context, x: number, y: number, size: number, color: string, style: FaceStyle, stretch: number, attached: boolean): void {
    if (style === "pixel") {
        bitmap(ctx, "tear", x, y, color, Math.max(2, size / 3));
        return;
    }
    ctx.save();
    ctx.translate(x, y);
    ctx.scale(size / 8, size / 8 * stretch);
    ctx.beginPath();
    ctx.moveTo(-1, attached ? -13 : -7);
    ctx.bezierCurveTo(-3, -5, -7, -1, -6.5, 5);
    ctx.bezierCurveTo(-6, 12, 5, 13, 6.5, 5);
    ctx.bezierCurveTo(8, -1, 2, -5, -1, attached ? -13 : -7);
    ctx.closePath();
    ctx.clip();
    const glass = ctx.createLinearGradient(-7, -8, 7, 12);
    glass.addColorStop(0, "#bbf5ff24");
    glass.addColorStop(0.42, tint(color, "#0c294d", 0.65) + "80");
    glass.addColorStop(0.73, "#66d4faad");
    glass.addColorStop(1, "#d8f8ffed");
    ctx.fillStyle = glass;
    ctx.fillRect(-9, -15, 18, 30);
    const reflection = ctx.createRadialGradient(-3.8, 0, 0, -3.8, 0, 5);
    reflection.addColorStop(0, "#edffffe8");
    reflection.addColorStop(0.45, "#a4eaff66");
    reflection.addColorStop(1, "#a4eaff00");
    ctx.fillStyle = reflection;
    ctx.fillRect(-9, -10, 18, 24);
    ctx.beginPath();
    ctx.moveTo(2, 9);
    ctx.quadraticCurveTo(5.5, 7.5, 5.2, 4);
    ctx.strokeStyle = "#d6f9ff9c";
    ctx.lineWidth = 0.8;
    ctx.lineCap = "round";
    ctx.stroke();
    ctx.restore();
}
function ripple(ctx: Context, x: number, y: number, progress: number, color: string, style: FaceStyle): void {
    for (let i = 0; i < 3; i++) {
        const p = (progress - i * 0.15) / (1 - i * 0.15);
        if (p < 0 || p >= 1)
            continue;
        const radius = 5 + p * 30;
        ctx.save();
        ctx.globalAlpha = (1 - p) * 0.82;
        if (style === "pixel") {
            const points: Point[] = [];
            const pitch = 3.5;
            for (let j = 0; j < 20; j++) {
                const angle = j * Math.PI / 10;
                const px = Math.round((x + Math.cos(angle) * radius) / pitch) * pitch;
                const py = Math.round((y + Math.sin(angle) * radius * 0.26) / pitch) * pitch;
                if (!points.some(([dx, dy]) => dx === px && dy === py))
                    points.push([px, py]);
            }
            dots(ctx, points, color, 1.1);
        }
        else {
            ctx.beginPath();
            ctx.ellipse(x, y, radius, Math.max(1, radius * 0.26), 0, 0, Math.PI * 2);
            ctx.lineWidth = 1.1;
            ctx.strokeStyle = color;
            ctx.stroke();
        }
        ctx.restore();
    }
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
function bang(ctx: Context, x: number, y: number, size: number, color: string, style: FaceStyle): void {
    if (style === "pixel") {
        bitmap(ctx, "bang", x, y, color, Math.max(3, size / 6));
        return;
    }
    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(.14);
    ctx.lineCap = "round";
    ctx.strokeStyle = color;
    ctx.lineWidth = size * .20;
    ctx.beginPath();
    ctx.moveTo(0, -size * .40);
    ctx.lineTo(0, size * .11);
    ctx.stroke();
    dots(ctx, [[0, size * .36]], color, size * .105);
    ctx.restore();
}
function anger(ctx: Context, x: number, y: number, scale: number, style: FaceStyle): void {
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
function sleepGlyph(ctx: Context, x: number, y: number, size: number, color: string, style: FaceStyle): void {
    if (style === "pixel") {
        bitmap(ctx, "z", x, y, color, Math.max(3, size / 5));
        return;
    }
    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(-.16);
    ctx.strokeStyle = color;
    ctx.lineCap = "round";
    ctx.lineJoin = "round";
    ctx.lineWidth = size * .15;
    ctx.beginPath();
    ctx.moveTo(-size * .32, -size * .40);
    ctx.lineTo(size * .32, -size * .40);
    ctx.lineTo(-size * .32, size * .40);
    ctx.lineTo(size * .32, size * .40);
    ctx.stroke();
    ctx.restore();
}
function effects(ctx: Context, frame: FaceFrame, color: string, style: FaceStyle): void {
    const { expression, age, moving, gaze } = frame;
    const time = moving ? age : .65;
    const pulse = moving ? Math.sin(time * 5) : 0;
    if (expression === "happy" || expression === "affection" || expression === "shy") {
        blush(ctx, 71 + gaze.x * .4, 136 + gaze.y, style);
        blush(ctx, 249 + gaze.x * .4, 136 + gaze.y, style);
    }
    if (expression === "affection") {
        for (const [x, y, size, offset] of [[48, 47, 12, 0], [160, 37, 10, .45], [270, 47, 16, .95]] as const) {
            const p = moving ? ((time + offset) % 2.3) / 2.3 : .5;
            ctx.save();
            ctx.globalAlpha = moving ? Math.min(1, p * 6 + .2, (1 - p) * 5) : 1;
            heart(ctx, x + (moving ? Math.sin(p * 4 + offset) * 4 : 0), y - p * 19, size * (.88 + Math.sin(p * Math.PI) * .19), style);
            ctx.restore();
        }
    }
    if (expression === "crying") {
        const tear = sampleTear(time, gaze.x, gaze.y, moving);
        const water = tint(color, "#c6efff", 0.35);
        if (tear.size > 0) {
            ctx.save();
            ctx.globalAlpha = tear.opacity;
            droplet(ctx, tear.x, tear.y, tear.size, water, style, tear.stretch, tear.attached);
            ctx.restore();
        }
        if (tear.ripple !== null)
            ripple(ctx, tear.x, tear.y, tear.ripple, water, style);
    }
    if (expression === "angry")
        anger(ctx, 277, 36, 1 + pulse * .10, style);
    if (expression === "surprised") {
        ctx.save();
        ctx.globalAlpha = moving ? .72 + .28 * (pulse + 1) / 2 : 1;
        bang(ctx, 270, 40 - pulse * 2, 25 + pulse * 2, "#ffd68c", style);
        bang(ctx, 289, 33 + pulse * 2, 16, "#ffd68c", style);
        ctx.restore();
    }
    if (expression === "sleepy") {
        for (const [i, offset] of [0, .35, .7].entries()) {
            const p = moving ? (time / 3 + offset) % 1 : .25 + i * .24;
            ctx.save();
            ctx.globalAlpha = moving ? .16 + .84 * Math.sin(p * Math.PI) : .85;
            sleepGlyph(ctx, 226 + p * 64, 55 - p * 35, 10 + p * 13, tint(color, "#ffffff", .22), style);
            ctx.restore();
        }
    }
    if (expression === "thinking") {
        for (let i = 0; i < 3; i++) {
            ctx.save();
            ctx.globalAlpha = moving ? .25 + .75 * (.5 + .5 * Math.sin(time * 5 - i * 1.6)) : .85;
            dots(ctx, [[145 + i * 15, 34]], color, style === "pixel" ? 2.25 : 3.4);
            ctx.restore();
        }
    }
}
export function renderFace(ctx: Context, frame: FaceFrame, requestedColor: string, style: FaceStyle, speech: SpeechFrame = silentSpeech): void {
    const color = isColor(requestedColor) ? requestedColor : defaultColor;
    ctx.save();
    ctx.setTransform(ctx.canvas.width / display.width, 0, 0, ctx.canvas.height / display.height, 0, 0);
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
    const settle = 1 + breath * .022;
    const expressionBounce = frame.moving && (expression === "happy" || expression === "affection" || expression === "surprised") ? Math.sin(frame.age * 20) * Math.exp(-frame.age * 5) * 4 : 0;
    const y = 100 + gaze.y + breath * 1.3 - expressionBounce;
    const eyeOpen = style === "pixel" ? Math.max(.19, openness) : openness;
    fillContour(ctx, transformContour(pose.left, 101 + gaze.x, y, settle, eyeOpen * settle), style, color, gradient);
    fillContour(ctx, transformContour(pose.right, 219 + gaze.x, y, settle, eyeOpen * settle), style, color, gradient);
    const mouthX = 160 + gaze.x * 0.4;
    const mouthY = 159 + gaze.y * 0.55 + breath * 0.7 - expressionBounce * 0.4;
    const smile = speechExpressionBend(pose);
    const talking = speechContours(speech, mouthX, mouthY, smile, style === "pixel" ? 7 : 5);
    if (talking) {
        const opening = ease((speech.openness - 0.075) / 0.28);
        const resting = transformContour(pose.mouth, mouthX, mouthY, 1 + breath * 0.025, 1);
        const outer = blendContour(resting, talking.outer, opening);
        const inner = transformContour(talking.inner, mouthX * (1 - opening), mouthY * (1 - opening),
            Math.max(0.01, opening), Math.max(0.01, opening));
        if (style === "pixel") {
            dots(ctx, hollowDots(outer, inner), gradient);
        }
        else {
            path(ctx, outer);
            ctx.moveTo(...inner[0]!);
            for (let i = 1; i < inner.length; i += 3) {
                ctx.bezierCurveTo(...inner[i]!, ...inner[i + 1]!, ...inner[i + 2]!);
            }
            ctx.closePath();
            ctx.fillStyle = gradient;
            ctx.fill("evenodd");
        }
    }
    else {
        fillContour(ctx, transformContour(pose.mouth, mouthX, mouthY, 1 + breath * 0.025, 1), style, color, gradient);
    }
    effects(ctx, frame, color, style);
    ctx.restore();
}
