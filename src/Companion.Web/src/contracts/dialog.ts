import type { Locale } from "../localization/messages.ts";

export const locales = ["uk-UA", "pl-PL", "en-US"] as const;
export const modes = ["auto", "ukrainian", "polish", "english"] as const;
export const traits = [
    "friendliness", "care", "humor", "sarcasm", "grumpiness", "selfIrony",
    "curiosity", "initiative", "talkativeness", "playfulness",
] as const;
export type LanguageMode = (typeof modes)[number];
export type Trait = (typeof traits)[number];
export type LanguageSource = "explicit" | "tutor" | "detected" | "previous" | "default";
export type DialogSettings = {
    mode: LanguageMode;
    tutorLocale: Locale | null;
    allowHumor: boolean;
    useContext?: boolean;
};
export type DialogRequest = Omit<DialogSettings, "useContext"> & {
    v: 1;
    correlationId: string;
    text: string;
    lastReliableLocale: Locale | null;
    history?: { user: string; assistant: string }[];
};
export const replyFaces = ["neutral", "happy", "angry", "offended", "crying"] as const;
export type ReplyFace = (typeof replyFaces)[number];
export type AiProvider = "fake" | "ollama";
export type DialogResponse = {
    v: 1;
    correlationId: string;
    provider: AiProvider;
    privacyMode: "guest";
    language: { locale: Locale; source: LanguageSource; lastReliableLocale: Locale | null };
} & (
    | { outcome: "completed" | "fallback"; text: string; emotion: ReplyFace }
    | { outcome: "suppressed" | "busy"; text: null; emotion: null }
);
export type Personality = { defaultLocale: Locale } & Record<Trait, number>;
export type PersonalityResponse = { v: 1; provider: AiProvider; profile: Personality };
const isProvider = (value: unknown): value is AiProvider =>
    value === "fake" || value === "ollama";

const record = (value: unknown): value is Record<string, unknown> =>
    typeof value === "object" && value !== null && !Array.isArray(value);
export const isLocale = (value: unknown): value is Locale =>
    locales.some((locale) => locale === value);
export const isMode = (value: unknown): value is LanguageMode =>
    modes.some((mode) => mode === value);
export const validText = (value: unknown): value is string =>
    typeof value === "string" && value.trim().length > 0 && value.length <= 600;

export function isDialogResponse(value: unknown, request: DialogRequest): value is DialogResponse {
    if (!record(value) || value.v !== 1 || value.correlationId !== request.correlationId ||
        !isProvider(value.provider) || value.privacyMode !== "guest" || !record(value.language)) return false;
    const language = value.language;
    if (!isLocale(language.locale) || !["explicit", "tutor", "detected", "previous", "default"].some((source) => source === language.source) ||
        (language.lastReliableLocale !== null && !isLocale(language.lastReliableLocale))) return false;
    const explicit = { ukrainian: "uk-UA", polish: "pl-PL", english: "en-US" } as const;
    if (request.mode !== "auto" && (language.source !== "explicit" || language.locale !== explicit[request.mode])) return false;
    if (request.mode === "auto" && request.tutorLocale &&
        (language.source !== "tutor" || language.locale !== request.tutorLocale)) return false;
    if (request.mode === "auto" && !request.tutorLocale &&
        !["detected", "previous", "default"].some((source) => source === language.source)) return false;
    if (language.source === "detected" ? language.lastReliableLocale !== language.locale :
        language.lastReliableLocale !== request.lastReliableLocale) return false;
    if (language.source === "previous" && language.locale !== request.lastReliableLocale) return false;
    if (language.source === "default" && request.lastReliableLocale !== null) return false;
    if (value.outcome === "completed" || value.outcome === "fallback") {
        return validText(value.text) && replyFaces.some((face) => face === value.emotion);
    }
    return (value.outcome === "suppressed" || value.outcome === "busy") && value.text === null && value.emotion === null;
}

export function isPersonalityResponse(value: unknown): value is PersonalityResponse {
    if (!record(value) || value.v !== 1 || !isProvider(value.provider) || !record(value.profile)) return false;
    const profile = value.profile;
    return isLocale(profile.defaultLocale) && traits.every((trait) => {
        const score = profile[trait];
        return typeof score === "number" && Number.isInteger(score) && score >= 0 && score <= 100;
    });
}
