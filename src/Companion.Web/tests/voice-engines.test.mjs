import test, { mock } from "node:test";
import assert from "node:assert/strict";
import { getSpeaker } from "../src/features/dialog/piperVoice.ts";

test("voice discovery preserves supported engines and rejects unknown engines", async () => {
    const fetch = mock.method(globalThis, "fetch", async () => Response.json({ voices: [
        { locale: "uk-UA", name: "Speaker_84", engine: "HolosTTS" },
        { locale: "en-US", name: "Kusal", engine: "Piper" },
        { locale: "pl-PL", name: "Unknown", engine: "Remote" },
    ] }));
    try {
        assert.deepEqual((await getSpeaker(new AbortController().signal)).voices, [
            { locale: "uk-UA", name: "Speaker_84", engine: "HolosTTS" },
            { locale: "en-US", name: "Kusal", engine: "Piper" },
        ]);
    } finally { fetch.mock.restore(); }
});
