import { test } from "node:test";
import assert from "node:assert/strict";
import { isDialogResponse, isPersonalityResponse, validText, traits } from "../src/contracts/dialog.ts";
import { DialogSession, dialogGeneration, initialDialog, DIALOG_TIMEOUT_MS } from "../src/features/dialog/dialogSession.ts";
import { dialogMessages } from "../src/localization/dialogMessages.ts";
import { sendDialog, getPersonality } from "../src/services/dialogApi.ts";

const id = "00000000-0000-4000-8000-000000000001";
const settings = { mode: "auto", tutorLocale: null, allowHumor: true };
const request = { ...settings, v: 1, correlationId: id, text: "Hello, how are you?", lastReliableLocale: null };
const state = { mood: 50, boredom: 50, emotion: "neutral", revision: 0, isMuted: false, isStopped: false, outputGeneration: 0, privacyMode: "guest", deviceMode: "simulated" };
const reply = (r = request, patch = {}) => ({ v: 1, correlationId: r.correlationId, provider: "fake", privacyMode: "guest", outcome: "completed", text: "Test reply", emotion: "happy", language: { locale: "en-US", source: "detected", lastReliableLocale: "en-US" }, ...patch });
const profile = { v: 1, provider: "fake", profile: { defaultLocale: "uk-UA", ...Object.fromEntries(traits.map((trait) => [trait, 80])) } };
function setup(send = async (r) => reply(r), read = async () => state) {
    let snapshot = initialDialog;
    const session = new DialogSession({ send, read }, (s) => { snapshot = s; }, () => id);
    session.setPermission(0);
    return { session, snapshot: () => snapshot };
}
function deferred() {
    let resolve;
    const promise = new Promise((done) => { resolve = done; });
    return { promise, resolve };
}

test("dialog contract rejects invalid identity, provider and payload", () => {
    assert.ok(isDialogResponse(reply(), request));
    for (const patch of [{ v: 2 }, { correlationId: "wrong" }, { provider: "cloud" }, { privacyMode: "owner" }, { text: " " }, { emotion: "sad" }, { outcome: "busy" }, { text: "x".repeat(601) }]) {
        assert.equal(isDialogResponse(reply(request, patch), request), false);
    }
    for (const emotion of ["angry", "offended", "crying"]) assert.ok(isDialogResponse(reply(request, { emotion }), request));
    assert.ok(isDialogResponse(reply(request, { outcome: "busy", text: null, emotion: null }), request));
    assert.equal(validText(" "), false);
    assert.equal(validText("x".repeat(600)), true);
});
test("language continuity and explicit/tutor precedence are validated", () => {
    const r = { ...request, mode: "polish", tutorLocale: "uk-UA", lastReliableLocale: "en-US" };
    assert.ok(isDialogResponse(reply(r, { language: { locale: "pl-PL", source: "explicit", lastReliableLocale: "en-US" } }), r));
    assert.equal(isDialogResponse(reply(r), r), false);
    const tutor = { ...request, tutorLocale: "uk-UA" };
    assert.ok(isDialogResponse(reply(tutor, { language: { locale: "uk-UA", source: "tutor", lastReliableLocale: null } }), tutor));
    assert.equal(isDialogResponse(reply(request, { language: { locale: "pl-PL", source: "detected", lastReliableLocale: "en-US" } }), request), false);
});
test("profile requires actual supported locale and all bounded integer traits", () => {
    assert.ok(isPersonalityResponse(profile));
    for (const patch of [{ humor: 101 }, { care: -1 }, { curiosity: 1.5 }, { defaultLocale: "fr-FR" }, { initiative: undefined }]) {
        assert.equal(isPersonalityResponse({ ...profile, profile: { ...profile.profile, ...patch } }), false);
    }
});
test("dialog catalogs have matching keys and all profile labels", () => {
    const keys = Object.keys(dialogMessages["en-US"]).sort();
    for (const catalog of Object.values(dialogMessages)) {
        assert.deepEqual(Object.keys(catalog).sort(), keys);
        for (const trait of traits) assert.ok(catalog[trait === "humor" ? "humorTrait" : trait]);
    }
});
test("session sends only the current text and last reliable locale, not history", async () => {
    const sent = [];
    const { session, snapshot } = setup(async (r) => {
        sent.push(r);
        return sent.length === 1 ? reply(r) : reply(r, { language: { locale: "en-US", source: "previous", lastReliableLocale: "en-US" } });
    });
    assert.equal(await session.send("Hello, how are you?", settings), true);
    assert.equal(await session.send("OK", settings), true);
    assert.equal(sent[1].lastReliableLocale, "en-US");
    assert.equal(sent[1].text, "OK");
    assert.equal("history" in sent[1], false);
    assert.equal(snapshot().turns.length, 2);
    session.clear();
    assert.equal(snapshot().lastReliableLocale, null);
    assert.equal(snapshot().turns.length, 0);
});
test("session retains the submitted wording and spacing", async () => {
    const original = "  розкаєени муні щось цікаве  ";
    const { session, snapshot } = setup(async (sent) => {
        assert.equal(sent.text, original);
        return reply(sent);
    });
    assert.equal(await session.send(original, settings), true);
    assert.equal(snapshot().turns[0].request.text, original);
});
test("session sends bounded recent completed turns only with consent and clears them", async () => {
    const sent = [];
    const { session } = setup(async (r) => {
        sent.push(r);
        return reply(r, { language: { locale: "en-US", source: r.lastReliableLocale ? "previous" : "detected", lastReliableLocale: "en-US" } });
    });
    await session.send("Hello", settings);
    await session.send("What do you mean?", { ...settings, useContext: true });
    assert.deepEqual(sent[1].history, [{ user: "Hello", assistant: "Test reply" }]);
    assert.equal("useContext" in sent[1], false);
    session.clear();
    await session.send("Hello again", { ...settings, useContext: true });
    assert.deepEqual(sent[2].history, []);
});
test("context keeps up to eight turns and drops the oldest in blocks of four", async () => {
    const sent = [];
    const { session } = setup(async (r) => { sent.push(r); return reply(r); });
    for (let i = 0; i < 14; i++) await session.send(`Hello ${i}`, { ...settings, useContext: true });
    assert.deepEqual(sent.map((r) => r.history.length), [0, 1, 2, 3, 4, 5, 6, 7, 8, 5, 6, 7, 8, 5]);
    assert.equal(sent[13].history.at(-1).user, "Hello 12");
});
test("blocked and concurrent sends never reach transport", async () => {
    const pending = deferred();
    let calls = 0;
    const { session, snapshot } = setup(() => { calls++; return pending.promise; });
    session.setPermission(null);
    assert.equal(await session.send("Hello", settings), false);
    session.setPermission(0);
    const first = session.send("Hello", settings);
    assert.ok(snapshot().pending);
    assert.equal(await session.send("Again", settings), false);
    pending.resolve(reply());
    await first;
    assert.equal(calls, 1);
});
test("cancel, clear and permission changes discard late replies", async () => {
    for (const cancel of [(s) => s.cancel(), (s) => s.clear(), (s) => s.setPermission(1), (s) => s.setPermission(null), (s) => s.dispose()]) {
        const pending = deferred();
        let signal;
        const { session, snapshot } = setup((r, s) => { signal = s; return pending.promise; });
        const turn = session.send("Hello", settings);
        cancel(session);
        assert.ok(signal.aborted);
        pending.resolve(reply());
        assert.equal(await turn, false);
        assert.equal(snapshot().turns.length, 0);
    }
});
test("reply requires a fresh unblocked matching host generation", async () => {
    for (const confirmed of [{ ...state, isMuted: true }, { ...state, isStopped: true }, { ...state, outputGeneration: 1 }]) {
        const { session, snapshot } = setup(undefined, async () => confirmed);
        assert.equal(await session.send("Hello", settings), false);
        assert.equal(snapshot().notice, "suppressed");
        assert.equal(snapshot().turns.length, 0);
    }
    assert.equal(dialogGeneration(null), null);
    assert.equal(dialogGeneration(state), 0);
});
test("failed, suppressed and busy replies neither update history nor retry", async () => {
    for (const outcome of ["busy", "suppressed", "failed"]) {
        let count = 0;
        const { session, snapshot } = setup(async (r) => {
            count++;
            if (outcome === "failed") throw new Error("offline");
            return reply(r, { outcome, text: null, emotion: null });
        });
        assert.equal(await session.send("Hello", settings), false);
        assert.equal(snapshot().notice, outcome);
        assert.equal(snapshot().lastReliableLocale, null);
        assert.equal(count, 1);
    }
});
test("history stays bounded at 30 completed turns", async () => {
    const { session, snapshot } = setup();
    for (let i = 0; i < 32; i++) await session.send(`Hello ${i}`, settings);
    assert.equal(snapshot().turns.length, 30);
    assert.equal(snapshot().turns[0].request.text, "Hello 2");
});
test("HTTP client accepts only correlated replies and structured busy responses", async (t) => {
    const signal = new AbortController().signal;
    const mocked = t.mock.method(globalThis, "fetch", async (url, options) => {
        assert.equal(url, "/api/chat");
        assert.equal(options.signal, signal);
        assert.deepEqual(JSON.parse(options.body), request);
        return new Response(JSON.stringify(reply()), { status: 200 });
    });
    assert.equal((await sendDialog(request, signal)).outcome, "completed");
    mocked.mock.mockImplementation(async () => new Response(JSON.stringify(reply(request, { outcome: "busy", text: null, emotion: null })), { status: 503 }));
    assert.equal((await sendDialog(request, signal)).outcome, "busy");
    mocked.mock.mockImplementation(async () => new Response(JSON.stringify(reply()), { status: 503 }));
    await assert.rejects(sendDialog(request, signal));
    mocked.mock.mockImplementation(async () => new Response(JSON.stringify(reply(request, { correlationId: "wrong" }))));
    await assert.rejects(sendDialog(request, signal));
    mocked.mock.mockImplementation(async () => new Response(JSON.stringify(profile)));
    assert.deepEqual(await getPersonality(signal), profile);
});

test("local provider allowlist accepts Ollama and rejects other providers", async () => {
    assert.ok(isDialogResponse(reply(request, { provider: "ollama" }), request));
    assert.ok(isPersonalityResponse({ ...profile, provider: "ollama" }));
    assert.equal(isPersonalityResponse({ ...profile, provider: "cloud" }), false);
    const { session, snapshot } = setup(async (r) => reply(r, { provider: "ollama" }));
    assert.equal(await session.send("Hello", settings), true);
    assert.equal(snapshot().turns[0].result.provider, "ollama");
});
test("client deadline includes the maximum provider deadline and state confirmation", () => {
    assert.equal(DIALOG_TIMEOUT_MS, 35_000);
});

test("speech receives only a new completed turn after final permission check", async () => {
    const outputs = [];
    for (const [outcome, confirmed] of [
        ["completed", state],
        ["fallback", state],
        ["completed", { ...state, isMuted: true }],
        ["completed", { ...state, isStopped: true }],
        ["completed", { ...state, outputGeneration: 1 }],
    ]) {
        const { session } = setup(async (r) => reply(r, { outcome }), async () => confirmed);
        await session.send("hi", settings, (answer) => outputs.push(answer.text));
    }
    assert.deepEqual(outputs, ["Test reply"]);
});
