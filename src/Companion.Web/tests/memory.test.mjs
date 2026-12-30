import { test } from "node:test";
import assert from "node:assert/strict";
import { isMemoryState } from "../src/contracts/memory.ts";
import { memoryMessages } from "../src/localization/memoryMessages.ts";
import { confirmFact, forgetAll, forgetFact, readMemory, switchMemory } from "../src/services/memoryApi.ts";

const fact = { id: 1, text: "Має кота Бублика.", source: "Мого кота звати Бублик.", learnedAt: "2026-12-30T19:00:00+00:00", pending: false };
const state = { v: 1, enabled: true, facts: [fact] };

test("memory contract rejects odd answers", () => {
    assert.ok(isMemoryState(state));
    for (const bad of [null, { ...state, v: 2 }, { ...state, enabled: "yes" }, { ...state, facts: [{ ...fact, id: "1" }] },
        { ...state, facts: [{ ...fact, learnedAt: "x" }] }, { ...state, facts: [{ ...fact, text: "x".repeat(161) }] }]) assert.equal(isMemoryState(bad), false);
});
test("memory texts have the same keys in every language", () => {
    const keys = Object.keys(memoryMessages["en-US"]).sort();
    for (const catalog of Object.values(memoryMessages)) assert.deepEqual(Object.keys(catalog).sort(), keys);
});
test("each memory action uses its own address", async (t) => {
    const calls = [];
    t.mock.method(globalThis, "fetch", async (url, options) => {
        calls.push(`${options.method} ${url} ${options.body ?? ""}`.trim());
        return new Response(JSON.stringify(state));
    });
    const signal = new AbortController().signal;
    await readMemory(signal); await switchMemory(true, signal); await confirmFact(1, signal); await forgetFact(1, signal); await forgetAll(signal);
    assert.deepEqual(calls, ["GET /api/memory", 'PUT /api/memory {"enabled":true}', "POST /api/memory/1/confirm", "DELETE /api/memory/1", "DELETE /api/memory"]);
});
