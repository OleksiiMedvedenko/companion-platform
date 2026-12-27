import { test, mock } from "node:test";
import assert from "node:assert/strict";
import { getSpeaker, isVoiceLocale, PiperVoice, speechChunks, synthesizePiper } from "../src/features/dialog/piperVoice.ts";

const tick = () => new Promise((resolve) => setImmediate(resolve));

test("discovery accepts only supported distinct voices", async () => {
    const fetch = mock.method(globalThis, "fetch", async () =>
        Response.json({ name: "Robi", voices: [
            { locale: "uk-UA", name: "Custom" }, { locale: "pl-PL", name: "Darkman" },
            { locale: "pl-PL", name: "Duplicate" }, { locale: "ru-RU", name: "Other" },
            { locale: "en-US", name: "" },
        ] }));
    try {
        assert.deepEqual(await getSpeaker(new AbortController().signal), { name: "Robi", voices: [
            { locale: "uk-UA", name: "Custom" }, { locale: "pl-PL", name: "Darkman" },
        ] });
        fetch.mock.mockImplementation(async () => Response.json({ name: "two words", voices: [] }));
        assert.equal((await getSpeaker(new AbortController().signal)).name, "Companion");
        assert.equal(isVoiceLocale("ru-RU"), false);
        fetch.mock.mockImplementation(async () => Response.json({ voices: "uk-UA" }));
        assert.deepEqual(await getSpeaker(new AbortController().signal), { name: "Companion", voices: [] });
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

test("long speech keeps every word, sentence breaks and surrogate pairs", () => {
    const text = "Перевір журнал збірки та звір версії. ".repeat(15).trim();
    const parts = speechChunks(text);
    assert.ok(parts.length > 1 && parts.every((part) => part.length <= 150 && part.endsWith(".")));
    assert.equal(parts.join(" "), text);
    const token = "а".repeat(149) + "😀" + "б".repeat(200);
    assert.equal(speechChunks(token).join(""), token);
    assert.ok(speechChunks(token).every((part) => part.isWellFormed()));
});

for (const cancel of [false, true]) {
    test(cancel ? "stop discards prefetched audio" : "plays chunks in order with one prefetched clip", async () => {
        const text = "Знайди першу помилку в журналі збірки. ".repeat(12).trim();
        const parts = speechChunks(text);
        const fetched = [], played = [], clips = [], states = [];
        const original = globalThis.Audio;
        const fetch = mock.method(globalThis, "fetch", async (_, options) => {
            fetched.push(JSON.parse(options.body).text);
            return new Response(new Uint8Array(44), { headers: { "Content-Type": "audio/wav" } });
        });
        globalThis.Audio = class {
            async play() { clips.push(this); this.onplaying(); }
            pause() {}
            removeAttribute() {}
        };
        try {
            const voice = new PiperVoice((state) => states.push(state), {
                start: (part) => played.push(part), end: () => {},
            });
            voice.play(text, "uk-UA");
            await tick();
            assert.equal(clips.length, 1);
            assert.deepEqual(fetched, parts.slice(0, 2));
            if (cancel) {
                const late = clips[0].onended;
                voice.stop();
                late();
                await tick();
                assert.equal(clips.length, 1);
            } else {
                for (let i = 0; i < parts.length; i++) {
                    clips[i].onended();
                    await tick();
                }
                assert.deepEqual(played, parts);
                assert.deepEqual(fetched, parts);
            }
            assert.deepEqual(states, ["speaking", "idle"]);
        } finally {
            fetch.mock.restore();
            if (original) globalThis.Audio = original;
            else delete globalThis.Audio;
        }
    });
}
