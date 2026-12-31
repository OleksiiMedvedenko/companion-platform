// Compare actual firmware emitter with the existing Studio pixel Canvas renderer.
// All animation times match the Studio renderer.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { expressions, poses, defaultColor } from "../../src/Companion.Web/src/features/face/faceModel.ts";
import { renderFace } from "../../src/Companion.Web/src/features/face/faceRenderer.ts";

const source = readFileSync(process.argv[2], "utf8").trim().split(/\r?\n/);
const frames = [];
for (const line of source) {
    if (line.startsWith("FRAME ")) {
        const [index, age, x, y] = line.slice(6).split(" ").map(Number);
        frames.push({ index, age, x, y, actual: [] });
    } else {
        frames.at(-1).actual.push(line.split(" ").map(Number));
    }
}
assert.ok(expressions.length >= 14);
assert.equal(frames.length, expressions.length * 12 * 3);
function expected(frame) {
    const groups = [];
    let points = [];
    const stack = [];
    const ctx = {
        canvas: { width: 320, height: 240 }, globalAlpha: 1, fillStyle: "#050911",
        save() { stack.push([this.globalAlpha, this.fillStyle]); },
        restore() { [this.globalAlpha,this.fillStyle]=stack.pop(); },
        setTransform() {}, fillRect() {}, moveTo() {},
        createLinearGradient() { return { addColorStop() {} }; },
        beginPath() { points=[]; },
        arc(x,y,r) { points.push([x,y,r]); },
        fill() { groups.push({ points, color: this.fillStyle, alpha: this.globalAlpha }); },
    };
    const expression = expressions[frame.index];
    const age = frame.age;
    renderFace(ctx, { expression, pose: poses[expression], age, moving:true,
        gaze: { x:frame.x,y:frame.y }, breath:0, openness:1 }, defaultColor, "pixel");
    const bg = 0x050911;
    return groups.flatMap(({points,color,alpha}) => {
        if(typeof color !== "string")return points.map(p=>[...p,null]);
        assert.match(color,/^#[a-fA-F0-9]{6}$/);
        const rgb=parseInt(color.slice(1),16);
        const blended=[16,8,0].reduce((v,s)=>v | (Math.round(((bg>>s)&255)+(((rgb>>s)&255)-((bg>>s)&255))*alpha)<<s),0);
        return points.map(p=>[...p,blended]);
    });
}
for (const frame of frames) {
    const want=expected(frame);
    const label=expressions[frame.index]+" age="+frame.age+" gaze="+[frame.x,frame.y];
    assert.equal(frame.actual.length,want.length,label);
    for(let i=0;i<want.length;i++) {
        for(let j=0;j<3;j++) assert.ok(Math.abs(frame.actual[i][j]-want[i][j])<1e-8,label);
        if(want[i][3] !== null)for(const shift of [16,8,0]) assert.ok(Math.abs(((frame.actual[i][3]>>shift)&255)-((want[i][3]>>shift)&255))<=1,label+" color");
    }
}
console.log(`PASS ${frames.length} full-face samples against actual Studio pixel Canvas (all ${expressions.length} expressions, positions, timing, alpha-to-background color).`);
