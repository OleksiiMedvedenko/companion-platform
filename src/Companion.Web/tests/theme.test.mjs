import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";
import { parseTheme, themes } from "../src/features/hub/theme.ts";

const css = readFileSync(new URL("../src/styles/themes.css", import.meta.url), "utf8");
const blocks = Object.fromEntries(themes.map((theme) => {
    const body = css.split(`[data-theme="${theme}"] {`)[1]?.split("\n}")[0] ?? "";
    return [theme, Object.fromEntries([...body.matchAll(/--([a-z-]+): ([^;]+);/g)].map(([, name, value]) => [name, value]))];
}));
const light = (hex) => [1, 3, 5].map((at) => parseInt(hex.slice(at, at + 2), 16) / 255)
    .map((c) => c <= 0.03928 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4).reduce((sum, c, i) => sum + c * [0.2126, 0.7152, 0.0722][i], 0);
const contrast = (a, b) => { const [low, high] = [light(a), light(b)].sort((x, y) => x - y); return (high + 0.05) / (low + 0.05); };

test("an unknown stored theme falls back to night", () => {
    for (const value of [null, "", "day", "NIGHT"]) assert.equal(parseTheme(value), "night");
    for (const theme of themes) assert.equal(parseTheme(theme), theme);
});

test("every theme sets the same values", () => {
    const names = Object.keys(blocks.night).sort();
    assert.ok(names.length > 30);
    for (const theme of themes) assert.deepEqual(Object.keys(blocks[theme]).sort(), names, theme);
});

test("text is readable in every theme", () => {
    const pairs = { text: ["bg", "side", "bar", "card", "well", "control", "said", "reply"], muted: ["bg", "bar", "card", "well", "control", "accent-soft"],
        "on-accent": ["accent", "accent-hover"], "accent-ink": ["accent-soft", "card"], ok: ["ok-bg", "card"], warn: ["warn-bg", "card"], bad: ["bad-bg"] };
    for (const theme of themes) for (const [ink, papers] of Object.entries(pairs)) for (const paper of papers) {
        assert.ok(contrast(blocks[theme][ink], blocks[theme][paper]) >= 4.5, `${theme}: ${ink} on ${paper}`);
    }
});
