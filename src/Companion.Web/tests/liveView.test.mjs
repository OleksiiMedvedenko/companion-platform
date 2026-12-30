import { test } from "node:test";
import assert from "node:assert/strict";
import { LiveView } from "../src/features/hub/liveView.ts";

const accepted = { accepted: true, reason: null, requestId: "x" };
const tick = () => new Promise((resolve) => setImmediate(resolve));

function fixture(script, answers = [accepted]) {
    const log = [], shown = [], open = new Set();
    let made = 0;
    const view = new LiveView({
        start: async () => { log.push("start"); return answers.length > 1 ? answers.shift() : answers[0]; },
        stop: async () => { log.push("stop"); },
        next: async (_, after, signal) => {
            const item = script.shift();
            if (item === undefined) return new Promise((_, reject) => signal.addEventListener("abort", () => reject(new Error("aborted"))));
            if (item instanceof Error) throw item;
            if (item && item !== "off") log.push(`after ${after}`);
            return item && item !== "off" ? { number: item, picture: {} } : item;
        },
    }, (snapshot) => shown.push(snapshot), { create: () => { const url = `blob:${++made}`; open.add(url); return url; }, revoke: (url) => assert.equal(open.delete(url), true) },
    async () => tick());
    return { view, log, shown, open, last: () => shown.at(-1) };
}

test("shows picture after picture and keeps only the newest", async () => {
    const f = fixture([1, null, 4, 5]);
    void f.view.start("s");
    while (f.last()?.url !== "blob:3") await tick();
    assert.deepEqual(f.log, ["start", "after 0", "after 1", "after 4"]);
    assert.deepEqual([...f.open], ["blob:3"]);
    f.view.stop();
    assert.deepEqual(f.last(), { state: "off", url: null, reason: null });
    assert.equal(f.open.size, 0);
    assert.equal(f.log.at(-1), "stop");
});

test("a short refusal is asked again, a real one is not", async () => {
    const busy = { accepted: false, reason: "notReady", requestId: null };
    const f = fixture(["off"], [busy, busy, accepted]);
    await f.view.start("s");
    assert.deepEqual([f.log.filter((x) => x === "start").length, f.last().state, f.last().reason], [3, "failed", "ended"]);
    const g = fixture([], [{ accepted: false, reason: "faulted", requestId: null }]);
    await g.view.start("s");
    assert.deepEqual([g.log, g.last().reason], [["start"], "faulted"]);
});

test("one lost request does not end the view, five in a row do", async () => {
    const lost = () => new Error("lost");
    const f = fixture([1, lost(), 2, lost(), lost(), lost(), lost(), lost()]);
    await f.view.start("s");
    assert.deepEqual([f.last().state, f.last().reason, f.open.size], ["failed", "unavailable", 0]);
    assert.deepEqual(f.log, ["start", "after 0", "after 1"]);
});

test("leaving before the start is answered still ends the view on the Host", async () => {
    const f = fixture([1]);
    const started = f.view.start("s");
    f.view.stop();
    await started;
    assert.equal(f.log.at(-1), "stop");
    assert.equal(f.last().state, "off");
});
