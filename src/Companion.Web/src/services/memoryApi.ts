import { isMemoryState } from "../contracts/memory.ts";
import type { MemoryState } from "../contracts/memory.ts";

async function call(path: string, method: string, signal: AbortSignal, body?: unknown): Promise<MemoryState> {
    const response = await fetch(`/api/memory${path}`, {
        method, signal, cache: "no-store",
        ...(body === undefined ? {} : { headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) }),
    });
    if (!response.ok) throw new Error("Memory unavailable.");
    const state: unknown = await response.json();
    if (!isMemoryState(state)) throw new Error("Invalid memory response.");
    return state;
}

export const readMemory = (signal: AbortSignal) => call("", "GET", signal);
export const switchMemory = (enabled: boolean, signal: AbortSignal) => call("", "PUT", signal, { enabled });
export const confirmFact = (id: number, signal: AbortSignal) => call(`/${id}/confirm`, "POST", signal);
export const forgetFact = (id: number, signal: AbortSignal) => call(`/${id}`, "DELETE", signal);
export const forgetAll = (signal: AbortSignal) => call("", "DELETE", signal);
