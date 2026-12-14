import assert from "node:assert/strict";
import { test } from "node:test";
import { expressions } from "../src/features/face/faceModel.ts";
import { messages } from "../src/localization/messages.ts";

test("all locale catalogs contain identical keys and expression labels", () => {
    const keys = Object.keys(messages["en-US"]).sort();
    for (const catalog of Object.values(messages)) {
        assert.deepEqual(Object.keys(catalog).sort(), keys);
        for (const expression of expressions)
            assert.ok(catalog[expression].trim());
    }
});
