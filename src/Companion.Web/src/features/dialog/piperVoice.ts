import type { Locale } from "../../localization/messages.ts";

export type VoiceStatus = "idle" | "speaking" | "unavailable" | "failed";
export type VoiceChoice = { enabled: boolean; uri: string };
export const silent: VoiceChoice = { enabled: false, uri: "" };
export type PiperVoiceInfo = { locale: Locale; name: string; engine?: "Piper" | "HolosTTS" };
export const voiceSamples: Record<Locale, string> = {
    "uk-UA": "Привіт! Я КоКо. Я не сплю, я просто дуже повільно моргаю.",
    "pl-PL": "Cześć! Tu KoKo. Nie śpię, tylko bardzo wolno mrugam.",
    "en-US": "Hi! I’m KoKo. I’m awake. That was just a very slow blink.",
};
export const isVoiceLocale = (value: unknown): value is Locale =>
    value === "uk-UA" || value === "pl-PL" || value === "en-US";

type Events = { start: (text: string) => void; end: () => void };

export async function getPiperVoices(signal: AbortSignal): Promise<PiperVoiceInfo[]> {
    try {
        const response = await fetch("/api/voice", { cache: "no-store", signal });
        const body: unknown = await response.json();
        if (!response.ok || typeof body !== "object" || body === null || !("voices" in body) ||
            !Array.isArray(body.voices)) return [];
        const voices: PiperVoiceInfo[] = [];
        for (const voice of body.voices) {
            if (typeof voice !== "object" || voice === null || !isVoiceLocale(voice.locale) ||
                typeof voice.name !== "string" || !voice.name.trim() || voice.name.length > 48 ||
                voices.some((item) => item.locale === voice.locale)) continue;
            if (voice.engine !== undefined && voice.engine !== "Piper" && voice.engine !== "HolosTTS") continue;
            voices.push(voice.engine ? { locale: voice.locale, name: voice.name, engine: voice.engine } :
                { locale: voice.locale, name: voice.name });
        }
        return voices;
    } catch {
        return [];
    }
}

export async function synthesizePiper(text: string, locale: Locale, signal: AbortSignal): Promise<Response> {
    const response = await fetch("/api/voice/" + locale, {
        method: "POST", cache: "no-store", signal,
        headers: { "Content-Type": "application/json" }, body: JSON.stringify({ text }),
    });
    if (!response.ok || response.headers.get("content-type")?.split(";")[0] !== "audio/wav")
        throw new Error("Voice unavailable.");
    return response;
}

export class PiperVoice {
    private active: AbortController | null = null;
    private audio: HTMLAudioElement | null = null;
    private url: string | null = null;
    private publish: (status: VoiceStatus) => void;
    private events: Events;

    constructor(publish: (status: VoiceStatus) => void, events: Events) {
        this.publish = publish;
        this.events = events;
    }

    stop(): void {
        if (!this.active) return;
        this.active.abort();
        this.active = null;
        if (this.audio) {
            this.audio.onplaying = this.audio.onended = this.audio.onerror = null;
            this.audio.pause();
            this.audio.removeAttribute("src");
            this.audio = null;
        }
        if (this.url) URL.revokeObjectURL(this.url);
        this.url = null;
        this.events.end();
        this.publish("idle");
    }

    play(text: string, locale: Locale): void {
        this.stop();
        const current = new AbortController();
        this.active = current;
        this.publish("speaking");
        void this.start(text, locale, current);
    }

    private async start(text: string, locale: Locale, current: AbortController): Promise<void> {
        try {
            const response = await synthesizePiper(text, locale, current.signal);
            const blob = await response.blob();
            if (this.active !== current) return;
            this.url = URL.createObjectURL(blob);
            const audio = new Audio(this.url);
            this.audio = audio;
            audio.onplaying = () => { if (this.active === current) this.events.start(text); };
            audio.onended = () => { if (this.active === current) this.stop(); };
            audio.onerror = () => {
                if (this.active !== current) return;
                this.stop();
                this.publish("failed");
            };
            await audio.play();
        } catch {
            if (this.active !== current) return;
            this.stop();
            this.publish("failed");
        }
    }
}
