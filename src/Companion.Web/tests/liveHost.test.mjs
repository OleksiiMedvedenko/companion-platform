import { test } from "node:test";
import assert from "node:assert/strict";
import { createEvent, isSimulationResult, isReactionCommand } from "../src/contracts/simulation.ts";
import { selectReaction, retainReaction, reactionExpression } from "../src/features/host/livePolicy.ts";
import { LiveSession, initialSnapshot } from "../src/features/host/liveSession.ts";
import { getPetState, sendSimulationEvent } from "../src/services/companionApi.ts";

const baseline = {
    mood: 50, boredom: 50, emotion: "neutral", revision: 0,
    outputGeneration: 0, isMuted: false, isStopped: false,
    privacyMode: "guest", deviceMode: "simulated",
};
const happy = { ...baseline, mood: 58, boredom: 45, emotion: "happy", revision: 1 };
const stopped = { ...baseline, isStopped: true, revision: 2, outputGeneration: 1 };
const now = Date.parse("2026-12-14T20:00:00Z");
const event = createEvent("sensor.head_touch", 2);
const command = {
    v: 1, id: crypto.randomUUID(), correlationId: event.correlationId,
    type: "device.reaction", issuedAt: new Date(now).toISOString(), ttlMs: 2000,
    outputGeneration: 0, payload: { emotion: "happy", animation: "blush" },
};
const result = { eventId: event.id, correlationId: event.correlationId, outcome: "applied", state: happy, reaction: command.payload, command };

function reply(input, state, reaction = null) {
    return {
        eventId: input.id, correlationId: input.correlationId, outcome: "applied", state,
        reaction, command: reaction ? { ...command, id: crypto.randomUUID(),
            correlationId: input.correlationId, issuedAt: new Date().toISOString(),
            outputGeneration: state.outputGeneration, payload: reaction } : null,
    };
}

function deferred() {
    let resolve;
    const promise = new Promise((done) => { resolve = done; });
    return { promise, resolve };
}

function harness(transport) {
    let snapshot = initialSnapshot;
    const session = new LiveSession(transport, (next) => { snapshot = next; });
    return { session, get snapshot() { return snapshot; } };
}

test("builds versioned events with unique ids and exact payloads", () => {
    assert.equal(event.v, 1);
    assert.equal(event.source, "simulator");
    assert.deepEqual(event.payload, { zone: 2, gesture: "tap" });
    assert.notEqual(event.id, event.correlationId);
    assert.deepEqual(createEvent("control.stop").payload, {});
    assert.notEqual(createEvent("control.stop").id, createEvent("control.stop").id);
});

test("validates the host reply and rejects malformed, mismatched and replayed commands", () => {
    assert.ok(isSimulationResult(result));
    assert.ok(isSimulationResult({ ...result, outcome: "duplicate", reaction: null, command: null }));
    assert.equal(isSimulationResult({ ...result, outcome: "duplicate" }), false);
    assert.equal(isSimulationResult({ ...result, outcome: ["applied"], command: null, reaction: null }), false);
    assert.equal(isSimulationResult({ ...result, command: { ...command, correlationId: crypto.randomUUID() } }), false);
    assert.equal(isSimulationResult({ ...result, state: stopped }), false);
    assert.equal(isReactionCommand({ ...command, ttlMs: 3000 }), false);
    assert.equal(isReactionCommand({ ...command, payload: { emotion: "happy", animation: "lookAround" } }), false);
    assert.equal(isReactionCommand({ ...command, issuedAt: "yesterday" }), false);
});

test("uses only confirmed current commands and maps display expressions", () => {
    const active = selectReaction(event, result, happy, 0, 100, now + 50);
    assert.ok(active);
    assert.equal(active.deadline, 2000);
    assert.equal(reactionExpression(active), "affection");
    assert.equal(reactionExpression(null), "neutral");
    assert.equal(reactionExpression({ ...active, command: { ...command, payload: { emotion: "happy", animation: "greeting" } } }), "happy");
    assert.equal(reactionExpression({ ...active, command: { ...command, payload: { emotion: "neutral", animation: "lookAround" } } }), "curious");
    assert.equal(selectReaction(event, result, { ...happy, revision: 2 }, 0, 100, now + 100), null);
    assert.equal(selectReaction(event, result, stopped, 0, 100, now + 100), null);
    assert.equal(selectReaction(event, result, { ...happy, outputGeneration: 1 }, 0, 100, now + 100), null);
    assert.equal(selectReaction(event, result, happy, 0, 100, now - 1), null);
    assert.equal(selectReaction(event, result, happy, 0, 2000, now + 10), null);
    assert.equal(selectReaction(event, result, happy, 0, 100, now + 2000), null);
    assert.equal(selectReaction(event, { ...result, eventId: crypto.randomUUID() }, happy, 0, 100, now + 50), null);
});

test("mute allows visual output while TTL, revision and generation prevent replay", () => {
    const muted = { ...happy, isMuted: true };
    const active = selectReaction(event, { ...result, state: muted }, muted, 0, 100, now + 100);
    assert.ok(active);
    assert.equal(retainReaction(active, muted, 1999), active);
    assert.equal(retainReaction(active, muted, 2000), null);
    assert.equal(retainReaction(active, { ...muted, revision: 2 }, 200), null);
    assert.equal(retainReaction(active, stopped, 200), null);
    assert.equal(retainReaction(active, { ...muted, outputGeneration: 2 }, 200), null);
});

test("live session confirms state before displaying a touch response", async (t) => {
    let state = baseline;
    const h = harness({ read: async () => state, send: async (input) => {
        state = happy;
        return reply(input, state, command.payload);
    } });
    t.after(() => h.session.dispose());
    await h.session.refresh();
    assert.equal(h.snapshot.active, null);
    await h.session.submit("sensor.head_touch", 2);
    assert.equal(h.snapshot.state.mood, 58);
    assert.equal(h.snapshot.last.event.payload.zone, 2);
    assert.equal(reactionExpression(h.snapshot.active), "affection");
    state = stopped;
    await h.session.refresh();
    assert.equal(h.snapshot.active, null);
});

test("stop preempts a pending normal event; late reply cannot resurrect output", async (t) => {
    const waiting = deferred();
    let state = baseline;
    let first;
    const h = harness({ read: async () => state, send: async (input) => {
        if (input.type === "sensor.head_touch") { first = input; return waiting.promise; }
        if (input.type === "control.stop") { state = stopped; return reply(input, state); }
        state = { ...baseline, revision: 3, outputGeneration: 2 };
        return reply(input, state);
    } });
    t.after(() => h.session.dispose());
    await h.session.refresh();
    const touch = h.session.submit("sensor.head_touch");
    const stopRequest = h.session.submit("control.stop");
    assert.equal(h.snapshot.localHold, true);
    assert.equal(h.snapshot.active, null);
    await stopRequest;
    assert.equal(h.snapshot.localHold, true);
    assert.equal(h.snapshot.state.isStopped, true);
    assert.equal(h.snapshot.pending, true);
    await h.session.submit("control.resume");
    assert.equal(h.snapshot.state.isStopped, true);
    waiting.resolve(reply(first, happy, command.payload));
    await touch;
    assert.equal(h.snapshot.active, null);
    assert.equal(h.snapshot.last.event.type, "control.stop");
    await h.session.submit("control.resume");
    assert.equal(h.snapshot.localHold, false);
    assert.equal(h.snapshot.state.outputGeneration, 2);
    assert.equal(h.snapshot.active, null);
});

test("failed stop holds local output until a confirmed explicit resume", async (t) => {
    let sends = 0;
    const h = harness({ read: async () => baseline, send: async (input) => {
        sends++;
        if (input.type === "control.stop") throw new Error("disconnected");
        return reply(input, baseline);
    } });
    t.after(() => h.session.dispose());
    await h.session.refresh();
    await h.session.submit("control.stop");
    assert.equal(h.snapshot.status, "offline");
    assert.equal(h.snapshot.localHold, true);
    await h.session.refresh();
    await h.session.submit("sensor.head_touch");
    assert.equal(sends, 1);
    await h.session.submit("control.resume");
    assert.equal(h.snapshot.localHold, false);
    assert.equal(sends, 2);
});

test("switching to local lab discards an in-flight reply without replay on return", async (t) => {
    const waiting = deferred();
    let first;
    const h = harness({ read: async () => happy, send: async (input) => {
        first = input;
        return waiting.promise;
    } });
    t.after(() => h.session.dispose());
    await h.session.refresh();
    const touch = h.session.submit("sensor.head_touch");
    h.session.setHidden(true);
    waiting.resolve(reply(first, happy, command.payload));
    await touch;
    assert.equal(h.snapshot.active, null);
    h.session.setHidden(false);
    await h.session.refresh();
    assert.equal(h.snapshot.active, null);
    assert.equal(h.snapshot.status, "online");
});

test("a cancelled poll cannot overwrite an accepted event response", async (t) => {
    const waiting = deferred();
    let reads = 0;
    const h = harness({ read: async () => {
        reads++;
        if (reads === 2) return waiting.promise;
        return reads === 1 ? baseline : happy;
    }, send: async (input) => reply(input, happy, command.payload) });
    t.after(() => h.session.dispose());
    await h.session.refresh();
    const old = h.session.refresh();
    await h.session.submit("sensor.head_touch");
    waiting.resolve(baseline);
    await old;
    assert.equal(h.snapshot.state.revision, 1);
    assert.ok(h.snapshot.active);
});


test("HTTP client posts exact event JSON and rejects a mismatched reply", async (t) => {
    const fetchMock = t.mock.method(globalThis, "fetch", async (url, init) => {
        assert.equal(url, "/api/sim/events");
        assert.equal(init.method, "POST");
        assert.equal(init.headers["Content-Type"], "application/json");
        assert.deepEqual(JSON.parse(init.body), event);
        return new Response(JSON.stringify(result), { status: 200 });
    });
    assert.deepEqual(await sendSimulationEvent(event, new AbortController().signal), result);
    assert.equal(fetchMock.mock.callCount(), 1);
    fetchMock.mock.mockImplementation(async () => new Response(JSON.stringify({
        ...result, eventId: crypto.randomUUID(),
    }), { status: 200 }));
    await assert.rejects(sendSimulationEvent(event, new AbortController().signal), /Invalid event response/);
});

test("HTTP client accepts a conflict receipt but does not retry failures", async (t) => {
    const conflict = { ...result, outcome: "conflict", reaction: null, command: null };
    const fetchMock = t.mock.method(globalThis, "fetch", async () =>
        new Response(JSON.stringify(conflict), { status: 409 }));
    assert.deepEqual(await sendSimulationEvent(event, new AbortController().signal), conflict);
    fetchMock.mock.mockImplementation(async () => new Response("Unavailable", { status: 503 }));
    await assert.rejects(sendSimulationEvent(event, new AbortController().signal), /503/);
    assert.equal(fetchMock.mock.callCount(), 2);
    fetchMock.mock.mockImplementation(async () => new Response(JSON.stringify({ ...happy, mood: 999 }), { status: 200 }));
    await assert.rejects(getPetState(new AbortController().signal), /Invalid state response/);
});

test("idle receipts distinguish suppression, quiet and a command without replay", async (t) => {
    const look = { emotion: "neutral", animation: "lookAround" };
    let mode = "suppressed";
    let state = baseline;
    const h = harness({
        read: async () => state,
        send: async (input) => {
            if (mode === "suppressed") {
                return { ...reply(input, state), outcome: "suppressed" };
            }
            state = { ...state, revision: state.revision + 1 };
            const response = reply(input, state, mode === "quiet" ? null : look);
            if (mode === "stale") {
                state = { ...state, revision: state.revision + 1 };
            }
            return response;
        },
    });
    t.after(() => h.session.dispose());
    await h.session.refresh();
    await h.session.submit("simulation.idle_check");
    assert.equal(h.snapshot.last.idle, "idleBlocked");
    assert.equal(h.snapshot.active, null);
    mode = "quiet";
    await h.session.submit("simulation.idle_check");
    assert.equal(h.snapshot.last.idle, "idleQuiet");
    assert.equal(h.snapshot.active, null);
    mode = "command";
    await h.session.submit("simulation.idle_check");
    assert.equal(h.snapshot.last.idle, "idleAccepted");
    assert.equal(reactionExpression(h.snapshot.active), "curious");
    mode = "stale";
    await h.session.submit("simulation.idle_check");
    assert.equal(h.snapshot.last.idle, "idleNotDisplayed");
    assert.equal(h.snapshot.active, null);
    await h.session.submit("desktop.login");
    assert.equal(h.snapshot.last.idle, null);
});
