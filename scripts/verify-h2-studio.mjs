import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { isReactionCommand } from "../src/Companion.Web/src/contracts/simulation.ts";
import { selectReaction, reactionExpression, retainReaction } from "../src/Companion.Web/src/features/host/livePolicy.ts";

const fixture = new URL("../contracts/device/v1/display.example.json", import.meta.url);
const [{ command, sessionId }, ack] = JSON.parse(readFileSync(fixture, "utf8"));
assert.equal(ack.sessionId, sessionId);
assert.equal(ack.commandId, command.id);
assert.equal(ack.correlationId, command.correlationId);
assert.equal(ack.outputGeneration, command.outputGeneration);

const state = { revision: 1, outputGeneration: 0, isStopped: false };
const event = { type: "desktop.login", id: "fixture", correlationId: command.correlationId };
const utc = Date.parse(command.issuedAt);
for (const [animation, emotion, pose] of [
    ["blush", "happy", "affection"],
    ["greeting", "happy", "happy"],
    ["lookAround", "neutral", "curious"],
]) {
    const current = { ...command, payload: { animation, emotion } };
    assert.ok(isReactionCommand(current));
    const result = { eventId: event.id, correlationId: event.correlationId, outcome: "applied", state, command: current };
    const active = selectReaction(event, result, state, 0, 100, utc + 100);
    assert.equal(reactionExpression(active), pose);
    assert.equal(retainReaction(active, state, 1999), active);
    assert.equal(retainReaction(active, state, 2000), null);
    assert.equal(retainReaction(active, { ...state, isStopped: true }, 101), null);
    assert.equal(retainReaction(active, { ...state, outputGeneration: 1 }, 101), null);
    assert.equal(selectReaction(event, result, state, 0, 1, utc + 2000), null);
}
console.log("PASS fixture identity, Studio mappings, expiry, Stop and generation");
