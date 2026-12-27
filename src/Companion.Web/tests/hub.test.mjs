import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";
import { emotions, isSendable, planned } from "../src/features/face/emotionCatalog.ts";
import { defaultColor, expressions } from "../src/features/face/faceModel.ts";
import { drowsyModes } from "../src/features/face/drowsyModel.ts";
import { defaultLook, parseLook } from "../src/features/hub/look.ts";
import { pageHash, pages, parseHash, preferredLocale } from "../src/features/hub/pages.ts";
import { ownChecks, ownSummary } from "../src/features/tests/ownChecks.ts";
import { dailyIds, testIds } from "../src/features/tests/robotTests.ts";
import { hubMessages } from "../src/localization/hubMessages.ts";
import { messages } from "../src/localization/messages.ts";

const root = new URL("../../../", import.meta.url);
const quoted = (text) => [...text.matchAll(/"([a-zA-Z]+)"/g)].map((match) => match[1]);

test("Studio, the Host and the robot know the same emotions, each listed once", () => {
    const listed = [...emotions.self, ...emotions.button];
    assert.equal(new Set(listed).size, listed.length);
    assert.deepEqual([...listed].sort(), [...expressions, ...drowsyModes].sort());
    assert.deepEqual(listed.filter((item) => !isSendable(item)), [...drowsyModes]);

    const host = readFileSync(new URL("src/Companion.Host/Contracts/Device/ExpressionExchange.cs", root), "utf8");
    const poses = /IsPose\([^)]*\)[^;]*;/.exec(host);
    assert.ok(poses, "ExpressionExchange.IsPose not found");
    assert.deepEqual(quoted(poses[0]).sort(), [...expressions].sort());
    const robot = readFileSync(new URL("firmware/device/ExpressionWire.hpp", root), "utf8");
    assert.deepEqual([...robot.matchAll(/\{"([a-z]+)", studio::Expression::/g)].map((match) => match[1]).sort(), [...expressions].sort());
    assert.ok(planned.every((item) => !listed.includes(item)));
});

test("every page has a link and a name in every language", () => {
    for (const page of pages) for (const locale of Object.keys(hubMessages)) {
        assert.deepEqual(parseHash(pageHash(page, locale)), { page, locale });
        assert.ok(hubMessages[locale].pages[page]);
    }
    assert.deepEqual(parseHash("#tests"), { page: "checks", locale: "uk-UA" });
    assert.deepEqual(parseHash("#tests/pl-PL"), { page: "checks", locale: "pl-PL" });
    for (const hash of ["", "#other", "#checks/de-DE", "#checks/uk-UA/x"]) assert.equal(parseHash(hash), null);
    assert.equal(preferredLocale(["de-DE", "uk"]), "uk-UA");
    assert.equal(preferredLocale([]), "en-US");
});

test("a damaged saved look falls back to the default", () => {
    const look = { style: "soft", color: "#FF8FAB", motion: false };
    assert.deepEqual(parseLook(JSON.stringify(look)), look);
    assert.equal(defaultLook.color, defaultColor);
    for (const text of [null, "", "{", "null", "[]", '{"style":"soft"}', JSON.stringify({ ...look, color: "red" })])
        assert.deepEqual(parseLook(text), defaultLook);
});

test("the photo and the head moves are not everyday checks", () => {
    assert.ok(dailyIds.every((id) => testIds.includes(id)));
    assert.deepEqual(testIds.filter((id) => !dailyIds.includes(id)), ["photo", "head"]);
});

test("own observations are plain text, and only the answered ones are listed", () => {
    for (const hub of Object.values(hubMessages)) {
        const lines = ownSummary(hub.own, { yes: hub.seen, no: hub.notSeen }, { looks: true, sleep: false });
        assert.deepEqual(lines, [`${hub.own.looks.title}: ${hub.seen}`, `${hub.own.sleep.title}: ${hub.notSeen}`]);
        assert.ok(ownChecks.every((id) => hub.own[id].about));
    }
});

test("visible texts call the product Companion", () => {
    const text = JSON.stringify([messages, hubMessages]);
    assert.doesNotMatch(text, /koko[^"]*"(?!:)|coco|коко/i);
});
