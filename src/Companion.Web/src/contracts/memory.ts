export type MemoryFact = { id: number; text: string; source: string; learnedAt: string; pending: boolean };
export type MemoryState = { v: 1; enabled: boolean; facts: MemoryFact[] };

const record = (value: unknown): value is Record<string, unknown> =>
    typeof value === "object" && value !== null && !Array.isArray(value);

const isFact = (value: unknown): value is MemoryFact =>
    record(value) && Number.isSafeInteger(value.id) && typeof value.text === "string" && value.text.length <= 160 &&
    typeof value.source === "string" && value.source.length <= 200 && typeof value.pending === "boolean" &&
    typeof value.learnedAt === "string" && !Number.isNaN(Date.parse(value.learnedAt));

export const isMemoryState = (value: unknown): value is MemoryState =>
    record(value) && value.v === 1 && typeof value.enabled === "boolean" &&
    Array.isArray(value.facts) && value.facts.length <= 200 && value.facts.every(isFact);
