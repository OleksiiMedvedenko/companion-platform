import { test, mock } from "node:test";
import assert from "node:assert/strict";
import { getPiperVoices, isVoiceLocale, PiperVoice, synthesizePiper } from "../src/features/dialog/piperVoice.ts";

const tick = () => new Promise((resolve) => setImmediate(resolve));

test("discovery accepts only supported distinct voices", async () => {
    const fetch = mock.method(globalThis, "fetch", async () =>
        Response.json({ voices: [
            { locale: "uk-UA", name: "Custom" }, { locale: "pl-PL", name: "Darkman" },
            { locale: "pl-PL", name: "Duplicate" }, { locale: "ru-RU", name: "Other" },
            { locale: "en-US", name: "" },
        ] }));
    try {
        assert.deepEqual(await getPiperVoices(new AbortController().signal), [
            { locale: "uk-UA", name: "Custom" }, { locale: "pl-PL", name: "Darkman" },
        ]);
        assert.equal(isVoiceLocale("ru-RU"), false);
        fetch.mock.mockImplementation(async () => Response.json({ voices: "uk-UA" }));
        assert.deepEqual(await getPiperVoices(new AbortController().signal), []);
    } finally { fetch.mock.restore(); }
});

test("synthesis routes the requested locale and rejects non-audio responses", async () => {
    const fetch = mock.method(globalThis, "fetch", async (url, options) => {
        assert.equal(url, "/api/voice/pl-PL");
        assert.deepEqual(JSON.parse(options.body), { text: "Cześć!" });
        return new Response(new Uint8Array(44), { headers: { "Content-Type": "audio/wav" } });
    });
    try {
        assert.equal((await synthesizePiper("Cześć!", "pl-PL", new AbortController().signal)).ok, true);
        fetch.mock.mockImplementation(async () => Response.json({ error: "unavailable" }));
        await assert.rejects(() => synthesizePiper("Hi", "en-US", new AbortController().signal));
    } finally { fetch.mock.restore(); }
});

test("stopping a pending synthesis prevents late audio playback", async () => {
    let resolve;
    const fetch = mock.method(globalThis, "fetch", () => new Promise((done) => { resolve = done; }));
    const events = [];
    try {
        const voice = new PiperVoice((state) => events.push(state), {
            start: () => events.push("start"), end: () => events.push("end"),
        });
        voice.play("Привіт!", "uk-UA");
        voice.stop();
        resolve(new Response(new Uint8Array(44), { headers: { "Content-Type": "audio/wav" } }));
        await tick();
        assert.deepEqual(events, ["speaking", "end", "idle"]);
    } finally { fetch.mock.restore(); }
});

test("failed local synthesis stops presentation and reports failure", async () => {
    const fetch = mock.method(globalThis, "fetch", async () => new Response(null, { status: 503 }));
    const events = [];
    try {
        const voice = new PiperVoice((state) => events.push(state), {
            start: () => events.push("start"), end: () => events.push("end"),
        });
        voice.play("Hello!", "en-US");
        await tick();
        assert.deepEqual(events, ["speaking", "end", "idle", "failed"]);
    } finally { fetch.mock.restore(); }
});
