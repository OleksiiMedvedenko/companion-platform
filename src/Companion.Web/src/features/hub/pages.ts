import type { Locale } from "../../localization/messages.ts";

export const pages = ["home", "chat", "emotions", "moves", "checks", "character", "settings"] as const;
export type Page = (typeof pages)[number];
const locales = ["en-US", "pl-PL", "uk-UA"] as const;

// "#checks/uk-UA" opens one page in one language. "#tests" is the older link of the simulator.
export function parseHash(hash: string): { page: Page; locale: Locale | null } | null {
    const [name, language, ...rest] = hash.replace(/^#/, "").split("/");
    const page = name === "tests" ? "checks" : pages.find((item) => item === name);
    if (!page || rest.length > 0) return null;
    const locale = locales.find((item) => item === language);
    if (language !== undefined && !locale) return null;
    return { page, locale: locale ?? (name === "tests" ? "uk-UA" : null) };
}

export function pageHash(page: Page, locale: Locale): string {
    return `#${page}/${locale}`;
}

export function preferredLocale(languages: readonly string[]): Locale {
    for (const language of languages) {
        const found = locales.find((item) => item.slice(0, 2) === language.slice(0, 2).toLowerCase());
        if (found) return found;
    }
    return "en-US";
}
