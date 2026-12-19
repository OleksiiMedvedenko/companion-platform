import type { DialogResponse } from "../../contracts/dialog.ts";
import type { Locale } from "../../localization/messages.ts";

export type VoiceStatus = "idle" | "speaking" | "unavailable" | "failed";
export type VoiceChoice = { enabled: boolean; uri: string };
export const silent: VoiceChoice = { enabled: false, uri: "" };
type VoiceEvents = {
    start: (text: string) => void;
    boundary: (index: number) => void;
    end: () => void;
};

export function localVoices(voices: SpeechSynthesisVoice[]) {
    return voices.filter((voice) => voice.localService === true &&
        ["uk-ua", "pl-pl", "en-us"].includes(voice.lang.toLowerCase()));
}

export class LocalVoice {
    private active: SpeechSynthesisUtterance | null = null;
    private synth: SpeechSynthesis;
    private create: (text: string) => SpeechSynthesisUtterance;
    private publish: (state: VoiceStatus) => void;
    private events?: VoiceEvents;

    constructor(synth: SpeechSynthesis, create: (text: string) => SpeechSynthesisUtterance,
        publish: (state: VoiceStatus) => void, events?: VoiceEvents) {
        this.synth = synth;
        this.create = create;
        this.publish = publish;
        this.events = events;
    }

    stop() {
        if (!this.active) return;
        this.active = null;
        this.synth.cancel();
        this.events?.end();
        this.publish("idle");
    }

    reply(result: DialogResponse, choice: VoiceChoice) {
        if (!choice.enabled || result.outcome !== "completed" || result.privacyMode !== "guest") return;
        this.play(result.text, result.language.locale, choice.uri);
    }

    play(text: string, locale: Locale, uri: string) {
        this.stop();
        try {
            const voice = localVoices(this.synth.getVoices()).find((item) =>
                item.lang.toLowerCase() === locale.toLowerCase() && (!uri || item.voiceURI === uri));
            if (!voice) {
                this.publish("unavailable");
                return;
            }
            const utterance = this.create(text.replace(/[<>]/g, " "));
            utterance.voice = voice;
            utterance.lang = locale;
            const finish = (status: VoiceStatus) => {
                if (this.active !== utterance) return;
                this.active = null;
                this.events?.end();
                this.publish(status);
            };
            utterance.onstart = () => {
                if (this.active === utterance) this.events?.start(utterance.text);
            };
            utterance.onboundary = (event) => {
                if (this.active === utterance) this.events?.boundary(event.charIndex);
            };
            utterance.onend = () => finish("idle");
            utterance.onerror = () => finish("failed");
            this.active = utterance;
            this.publish("speaking");
            this.synth.speak(utterance);
        } catch {
            this.active = null;
            this.events?.end();
            this.publish("failed");
        }
    }
}
