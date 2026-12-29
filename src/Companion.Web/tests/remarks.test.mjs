import assert from "node:assert/strict";
import test from "node:test";
import { Grumbler, quietMs, remarks } from "../src/features/hub/remarks.ts";

const report = (pets, feeling) => ({ pose: "neutral", source: "own", talking: false, rest: "awake", move: "none", feeling, pets });

test("a remark needs a new petting that annoyed the robot", () => {
    const grumbler = new Grumbler(() => .9);
    const say = (pets, feeling, now, allowed = true) => grumbler.follow(report(pets, feeling), allowed, "uk-UA", now);
    assert.equal(say(20, "annoyed", 0), null); // opening Studio is no petting
    assert.equal(say(21, "pleased", 1000), null);
    assert.equal(say(22, "enough", 2000), null);
    assert.equal(say(23, "annoyed", 3000, false), null);
    const first = say(24, "annoyed", 4000);
    assert.ok(remarks["uk-UA"].annoyed.includes(first));
    assert.equal(say(24, "annoyed", 5000 + quietMs), null);
    assert.equal(say(25, "offended", 6000), null); // too soon
    const second = say(26, "offended", 5000 + quietMs);
    assert.ok(remarks["uk-UA"].offended.includes(second));
    assert.equal(grumbler.follow(null, true, "uk-UA", 200000), null);
    assert.equal(say(3, "annoyed", 200001), null); // the robot restarted
});

test("remarks do not repeat at once and do not come every time", () => {
    let seed = 7;
    const grumbler = new Grumbler(() => (seed = (seed * 48271) % 2147483647) / 2147483647);
    const said = [];
    for (let pets = 0; pets < 400; pets++) said.push(grumbler.follow(report(pets, "annoyed"), true, "pl-PL", pets * quietMs));
    const lines = said.filter(Boolean);
    assert.ok(lines.length > 120 && lines.length < 280);
    assert.ok(lines.every((line, index) => line !== lines[index - 1]));
    assert.equal(new Set(lines).size, remarks["pl-PL"].annoyed.length);
});

test("every language has short lines of its own", () => {
    for (const lines of Object.values(remarks)) for (const line of [...lines.annoyed, ...lines.offended]) assert.ok(line.length <= 70);
    assert.ok(!/[ыэъё]/i.test(JSON.stringify(remarks)));
});
