import { test } from "node:test";
import assert from "node:assert/strict";
import { LocalVoice, localVoices, silent } from "../src/features/dialog/localVoice.ts";

const local = { lang: "uk-UA", voiceURI: "local", localService: true };
const remote = { ...local, voiceURI: "remote", localService: false };
const choice = { enabled: true, uri: "" };
const result = { privacyMode: "guest", language: { locale: "uk-UA" }, outcome: "completed", text: "Привіт!" };
function setup(voices = [remote, local]) {
    const calls = [];
    const states = [];
    const voice = new LocalVoice({
        getVoices: () => voices,
        cancel: () => calls.push("cancel"),
        speak: (item) => calls.push(item),
    }, (text) => ({ text }), (status) => states.push(status));
    return { voice, calls, states };
}

test("only exact local voices and eligible new turns", () => {
    assert.deepEqual(localVoices([remote, local, { ...local, lang: "ru-RU" }]), [local]);
    const { voice, calls } = setup();
    voice.reply(result, silent);
    for (const outcome of ["fallback", "busy", "suppressed"]) voice.reply({ ...result, outcome }, choice);
    voice.reply({ ...result, privacyMode: "owner" }, choice);
    assert.equal(calls.length, 0);
    voice.reply(result, choice);
    assert.equal(calls[0].voice, local);
    assert.equal(calls[0].lang, "uk-UA");
});

test("no cloud or implicit language fallback", () => {
    for (const pool of [[], [remote], [{ ...local, lang: "pl-PL" }]]) {
        const { voice, calls, states } = setup(pool);
        voice.reply(result, choice);
        assert.deepEqual(calls, []);
        assert.deepEqual(states, ["unavailable"]);
    }
    const { voice, calls } = setup();
    voice.reply(result, { enabled: true, uri: "remote" });
    assert.equal(calls.length, 0);
});

test("cancel replaces playback and stale callbacks cannot affect a new turn", () => {
    const { voice, calls, states } = setup();
    voice.reply(result, choice);
    voice.reply(result, choice);
    assert.equal(calls[1], "cancel");
    calls[0].onerror();
    assert.equal(states.at(-1), "speaking");
    voice.stop();
    calls[2].onend();
    voice.stop();
    assert.equal(calls.length, 4);
    assert.equal(states.at(-1), "idle");
});
