import type { Locale } from "../../localization/messages.ts";

export type VoiceStatus = "idle" | "speaking" | "unavailable" | "failed";
export type VoiceChoice = { enabled: boolean; uri: string };
export const silent: VoiceChoice = { enabled: false, uri: "" };
export type PiperVoiceInfo = { locale: Locale; name: string; engine?: "Piper" | "HolosTTS" };
export const voiceSamples: Record<Locale, (name: string) => string> = {
    "uk-UA": (name) => `Привіт! Я ${name}. Я не сплю, я просто дуже повільно моргаю.`,
    "pl-PL": (name) => `Cześć! Tu ${name}. Nie śpię, tylko bardzo wolno mrugam.`,
    "en-US": (name) => `Hi! I’m ${name}. I’m awake. That was just a very slow blink.`,
};
export const isVoiceLocale = (value: unknown): value is Locale =>
    value === "uk-UA" || value === "pl-PL" || value === "en-US";

type Events = { start: (text: string) => void; end: () => void };

const none = { name: "Companion", voices: [] };

// The Host knows the name; it may be a private one that is not in this repository.
export async function getSpeaker(signal: AbortSignal): Promise<{ name: string; voices: PiperVoiceInfo[] }> {
    try {
        const response = await fetch("/api/voice", { cache: "no-store", signal });
        const body: unknown = await response.json();
        if (!response.ok || typeof body !== "object" || body === null || !("voices" in body) ||
            !Array.isArray(body.voices)) return none;
        const voices: PiperVoiceInfo[] = [];
        for (const voice of body.voices) {
            if (typeof voice !== "object" || voice === null || !isVoiceLocale(voice.locale) ||
                typeof voice.name !== "string" || !voice.name.trim() || voice.name.length > 48 ||
                voices.some((item) => item.locale === voice.locale)) continue;
            if (voice.engine !== undefined && voice.engine !== "Piper" && voice.engine !== "HolosTTS") continue;
            voices.push(voice.engine ? { locale: voice.locale, name: voice.name, engine: voice.engine } :
                { locale: voice.locale, name: voice.name });
        }
        const name = "name" in body && typeof body.name === "string" && /^[\p{L}\p{N}]{1,24}$/u.test(body.name) ? body.name : none.name;
        return { name, voices };
    } catch {
        return none;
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

export function speechChunks(text: string): string[] {
    const parts: string[] = [];
    let rest = text.trim();
    while (rest.length > 150) {
        const window = rest.slice(0, 151);
        const breaks = [...window.matchAll(/[.!?…](?=\s)|\n/gu)];
        const sentence = breaks.filter((match) => match.index >= 30).at(-1);
        let cut = sentence ? sentence.index + 1 : window.search(/\s+\S*$/u);
        if (cut < 30 || cut > 150) cut = 150;
        if (/[\uD800-\uDBFF]/u.test(rest[cut - 1]!)) cut--;
        parts.push(rest.slice(0, cut).trim());
        rest = rest.slice(cut).trimStart();
    }
    if (rest) parts.push(rest);
    return parts;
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
        this.releaseAudio();
        this.events.end();
        this.publish("idle");
    }

    private releaseAudio(): void {
        if (this.audio) {
            this.audio.onplaying = this.audio.onended = this.audio.onerror = null;
            this.audio.pause();
            this.audio.removeAttribute("src");
            this.audio = null;
        }
        if (this.url) URL.revokeObjectURL(this.url);
        this.url = null;
    }

    play(text: string, locale: Locale): void {
        this.stop();
        const current = new AbortController();
        this.active = current;
        this.publish("speaking");
        void this.start(text, locale, current);
    }

    private async start(text: string, locale: Locale, current: AbortController): Promise<void> {
        const parts = speechChunks(text);
        const load = async (part: string) => {
            try {
                const response = await synthesizePiper(part, locale, current.signal);
                return await response.blob();
            } catch {
                return null;
            }
        };
        try {
            let pending: Promise<Blob | null> | null = parts.length ? load(parts[0]!) : null;
            for (const [index, part] of parts.entries()) {
                const blob = await pending;
                if (this.active !== current) return;
                if (!blob) throw new Error("Voice unavailable.");
                this.url = URL.createObjectURL(blob);
                const audio = new Audio(this.url);
                this.audio = audio;
                const next = parts[index + 1];
                const ended = new Promise<void>((resolve, reject) => {
                    const finish = () => resolve();
                    current.signal.addEventListener("abort", finish, { once: true });
                    audio.onplaying = () => {
                        if (this.active === current && this.audio === audio) this.events.start(part);
                    };
                    audio.onended = () => {
                        current.signal.removeEventListener("abort", finish);
                        resolve();
                    };
                    audio.onerror = () => reject(new Error("Playback failed."));
                    void audio.play().catch(reject);
                });
                pending = next && this.active === current ? load(next) : null;
                await ended;
                if (this.active !== current) return;
                this.releaseAudio();
                if (next) this.events.end();
            }
            if (this.active === current) this.stop();
        } catch {
            if (this.active !== current) return;
            this.stop();
            this.publish("failed");
        }
    }
}
