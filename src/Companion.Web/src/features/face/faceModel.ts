export const expressions = [
    "neutral",
    "happy",
    "affection",
    "sad",
    "angry",
    "sleepy",
    "surprised",
    "curious",
    "shy",
    "wink",
    "skeptical",
    "thinking",
    "crying",
    "offended",
] as const;
export type Expression = (typeof expressions)[number];
export type FaceStyle = "soft" | "pixel";
export type Gaze = { x: number; y: number };
export type RandomSource = () => number;
export type Point = readonly [number, number];
export type Contour = readonly Point[];
export type FacePose = { left: Contour; right: Contour; mouth: Contour };

export const defaultColor = "#63D9FF";
export const palette = [
    "#63D9FF",
    "#8AA4FF",
    "#A8F0CB",
    "#F6A8D9",
    "#FFD28C",
] as const;
export const centeredGaze: Gaze = { x: 0, y: 0 };
export const display = {
    width: 320,
    height: 240,
    dotPitch: 6,
    dotRadius: 2.25,
} as const;

export function randomDelay(
    min: number,
    max: number,
    random: RandomSource = Math.random,
): number {
    return Math.round(min + (max - min) * Math.max(0, Math.min(1, random())));
}
export function randomGaze(random: RandomSource = Math.random): Gaze {
    return { x: randomDelay(-12, 12, random), y: randomDelay(-6, 6, random) };
}
export function isColor(value: string): boolean {
    return /^#[0-9a-f]{6}$/i.test(value);
}
export function clamp(value: number, min = 0, max = 1): number {
    return Math.min(max, Math.max(min, value));
}
export function ease(value: number): number {
    const t = clamp(value);
    return t * t * (3 - 2 * t);
}
export function lerp(a: number, b: number, t: number): number {
    return a + (b - a) * t;
}

const curve = (...points: Point[]): Contour => points;
const mirror = (shape: Contour): Contour => {
    const reflected = shape.map(([x, y]): Point => [-x, y]).reverse();
    return [...reflected.slice(6, 12), ...reflected.slice(0, 7)];
};
const scale = (shape: Contour, sx: number, sy: number): Contour =>
    shape.map(([x, y]) => [x * sx, y * sy]);
const oval = (rx: number, ry: number): Contour =>
    curve(
        [-rx, 0],
        [-rx, -ry * 0.72],
        [-rx * 0.58, -ry],
        [0, -ry],
        [rx * 0.58, -ry],
        [rx, -ry * 0.72],
        [rx, 0],
        [rx, ry * 0.72],
        [rx * 0.58, ry],
        [0, ry],
        [-rx * 0.58, ry],
        [-rx, ry * 0.72],
        [-rx, 0],
    );
const calm = curve(
    [-31, 0],
    [-31, -25],
    [-20, -35],
    [0, -35],
    [20, -35],
    [31, -25],
    [31, 0],
    [31, 25],
    [20, 35],
    [0, 35],
    [-20, 35],
    [-31, 25],
    [-31, 0],
);
const smileEye = curve(
    [-34, 11],
    [-28, -10],
    [-13, -23],
    [0, -23],
    [13, -23],
    [28, -10],
    [34, 11],
    [37, 19],
    [25, 19],
    [0, -5],
    [-25, 19],
    [-37, 19],
    [-34, 11],
);
const sadEye = curve(
    [-33, -1],
    [-33, -13],
    [-25, -13],
    [-11, -18],
    [6, -23],
    [21, -37],
    [27, -31],
    [40, -18],
    [35, 29],
    [5, 33],
    [-21, 37],
    [-35, 20],
    [-33, -1],
);
const angryEye = curve(
    [-35, -11],
    [-36, -22],
    [-28, -25],
    [-15, -20],
    [3, -15],
    [21, -2],
    [34, -2],
    [39, 12],
    [22, 27],
    [0, 27],
    [-24, 27],
    [-36, 10],
    [-35, -11],
);
const sleepyEye = curve(
    [-33, 6],
    [-34, 0],
    [-28, -1],
    [-19, 3],
    [-5, 10],
    [17, 9],
    [33, 1],
    [37, 7],
    [30, 17],
    [0, 20],
    [-24, 21],
    [-34, 13],
    [-33, 6],
);
const winkEye = curve(
    [-32, 4],
    [-34, -2],
    [-27, -5],
    [-17, -1],
    [0, 8],
    [19, 0],
    [32, -5],
    [37, 0],
    [27, 14],
    [0, 14],
    [-19, 14],
    [-34, 10],
    [-32, 4],
);
const skepticEye = curve(
    [-33, -10],
    [-32, -21],
    [-19, -25],
    [0, -23],
    [16, -22],
    [28, -19],
    [33, -18],
    [36, 1],
    [26, 22],
    [0, 23],
    [-23, 24],
    [-34, 8],
    [-33, -10],
);
const smallSmile = curve(
    [-14, -3],
    [-11, -7],
    [-8, -3],
    [0, -1],
    [8, -3],
    [11, -7],
    [14, -3],
    [17, 3],
    [8, 8],
    [0, 8],
    [-8, 8],
    [-17, 3],
    [-14, -3],
);
const bigSmile = curve(
    [-20, -6],
    [-21, -10],
    [-12, -6],
    [0, -4],
    [12, -6],
    [21, -10],
    [20, -6],
    [20, 7],
    [9, 15],
    [0, 15],
    [-9, 15],
    [-20, 7],
    [-20, -6],
);
const frown = curve(
    [-15, 5],
    [-18, 0],
    [-8, -10],
    [0, -10],
    [8, -10],
    [18, 0],
    [15, 5],
    [13, 9],
    [7, 3],
    [0, 1],
    [-7, 3],
    [-13, 9],
    [-15, 5],
);
const pout = curve(
    [-14, 3],
    [-16, -1],
    [-9, -6],
    [0, -6],
    [9, -6],
    [16, -1],
    [14, 3],
    [13, 6],
    [6, 2],
    [0, 2],
    [-6, 2],
    [-13, 6],
    [-14, 3],
);
const smirk = curve(
    [-15, 0],
    [-15, -4],
    [-7, 0],
    [0, 1],
    [7, 1],
    [13, -9],
    [17, -8],
    [22, 2],
    [9, 9],
    [0, 9],
    [-9, 9],
    [-15, 5],
    [-15, 0],
);
const pose = (left: Contour, right: Contour, mouth: Contour): FacePose => ({
    left,
    right,
    mouth,
});
const aside = (shape: Contour, x: number, y: number): Contour => shape.map(([a, b]) => [a + x, b + y]);
export const poses: Record<Expression, FacePose> = {
    neutral: pose(calm, calm, smallSmile),
    happy: pose(smileEye, smileEye, bigSmile),
    affection: pose(
        scale(smileEye, 1.03, 1.1),
        scale(smileEye, 1.03, 1.1),
        scale(bigSmile, 1.1, 1),
    ),
    sad: pose(sadEye, mirror(sadEye), frown),
    angry: pose(angryEye, mirror(angryEye), pout),
    sleepy: pose(sleepyEye, sleepyEye, oval(7, 5)),
    surprised: pose(oval(30, 42), oval(30, 42), oval(11, 14)),
    curious: pose(scale(calm, 0.92, 1.1), scale(calm, 1.03, 0.76), smirk),
    shy: pose(
        scale(sadEye, 0.88, 0.68),
        scale(mirror(sadEye), 0.88, 0.68),
        scale(smallSmile, 0.76, 0.9),
    ),
    wink: pose(winkEye, scale(calm, 0.95, 0.9), smirk),
    skeptical: pose(skepticEye, scale(calm, 0.9, 0.88), mirror(smirk)),
    thinking: pose(
        scale(calm, 0.85, 0.92),
        scale(calm, 0.85, 0.92),
        oval(6, 6),
    ),
    crying: pose(
        scale(sadEye, 1.02, 0.56),
        scale(mirror(sadEye), 1.02, 0.56),
        scale(bigSmile, 0.8, -0.85),
    ),
    // Half closed, looking past you.
    offended: pose(
        aside(scale(angryEye, 0.98, 0.56), 20, 6),
        aside(scale(mirror(angryEye), 0.9, 0.5), 20, 6),
        aside(scale(frown, 1.05, 0.95), 12, 2),
    ),
};

export function blendContour(
    from: Contour,
    to: Contour,
    progress: number,
): Contour {
    const t = clamp(progress);
    if (t === 0) return from;
    if (t === 1) return to;
    return from.map(([x, y], i) => {
        const end = to[i]!;
        return [lerp(x, end[0], t), lerp(y, end[1], t)];
    });
}
export function blendPose(
    from: FacePose,
    to: FacePose,
    progress: number,
): FacePose {
    return {
        left: blendContour(from.left, to.left, progress),
        right: blendContour(from.right, to.right, progress),
        mouth: blendContour(from.mouth, to.mouth, progress),
    };
}
export function transformContour(
    shape: Contour,
    x: number,
    y: number,
    sx = 1,
    sy = 1,
): Contour {
    return shape.map(([px, py]) => [x + px * sx, y + py * sy]);
}
export function contourPath(shape: Contour): string {
    const p = (point: Point) =>
        point.map((v) => Number(v.toFixed(2))).join(" ");
    let path = `M${p(shape[0]!)}`;
    for (let i = 1; i < shape.length; i += 3)
        path += ` C${p(shape[i]!)} ${p(shape[i + 1]!)} ${p(shape[i + 2]!)}`;
    return `${path} Z`;
}
export function eyePath(
    expression: Expression,
    side: "left" | "right",
): string {
    return contourPath(poses[expression][side]);
}
export const mouthPaths = Object.fromEntries(
    expressions.map((e) => [
        e,
        contourPath(transformContour(poses[e].mouth, 160, 159)),
    ]),
) as Record<Expression, string>;

export function sampleContour(shape: Contour, steps = 8): Point[] {
    const points: Point[] = [shape[0]!];
    for (let i = 1; i < shape.length; i += 3) {
        const a = shape[i - 1]!,
            b = shape[i]!,
            c = shape[i + 1]!,
            d = shape[i + 2]!;
        for (let j = 1; j <= steps; j++) {
            const t = j / steps,
                u = 1 - t;
            points.push([
                u * u * u * a[0] +
                    3 * u * u * t * b[0] +
                    3 * u * t * t * c[0] +
                    t * t * t * d[0],
                u * u * u * a[1] +
                    3 * u * u * t * b[1] +
                    3 * u * t * t * c[1] +
                    t * t * t * d[1],
            ]);
        }
    }
    return points;
}
export function containsPoint(
    polygon: readonly Point[],
    x: number,
    y: number,
): boolean {
    let inside = false;
    for (let i = 0, j = polygon.length - 1; i < polygon.length; j = i++) {
        const [ax, ay] = polygon[i]!,
            [bx, by] = polygon[j]!;
        if (ay > y !== by > y && x < ((bx - ax) * (y - ay)) / (by - ay) + ax)
            inside = !inside;
    }
    return inside;
}
export function matrixDots(shape: Contour): Point[] {
    const polygon = sampleContour(shape);
    const xs = polygon.map((p) => p[0]),
        ys = polygon.map((p) => p[1]);
    const pitch = display.dotPitch,
        offset = pitch / 2;
    const start = (v: number) =>
        Math.ceil((Math.max(0, v) - offset) / pitch) * pitch + offset;
    const dots: Point[] = [];
    for (
        let y = start(Math.min(...ys));
        y <= Math.min(display.height - offset, Math.max(...ys));
        y += pitch
    ) {
        for (
            let x = start(Math.min(...xs));
            x <= Math.min(display.width - offset, Math.max(...xs));
            x += pitch
        ) {
            if (containsPoint(polygon, x, y)) dots.push([x, y]);
        }
    }
    return dots;
}
