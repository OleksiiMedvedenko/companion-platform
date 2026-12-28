// Colors and background of Studio. The face of the robot has its own color in look.ts.
export const themes = ["night", "workshop", "forest", "evening"] as const;
export type Theme = (typeof themes)[number];
const key = "companion.theme";

export function parseTheme(value: string | null): Theme {
    return themes.find((item) => item === value) ?? "night";
}

export function loadTheme(): Theme {
    try { return parseTheme(window.localStorage.getItem(key)); } catch { return "night"; }
}

export function applyTheme(theme: Theme): void {
    document.documentElement.dataset.theme = theme;
}

export function saveTheme(theme: Theme): void {
    applyTheme(theme);
    try { window.localStorage.setItem(key, theme); } catch { /* Storage may be blocked. */ }
}
