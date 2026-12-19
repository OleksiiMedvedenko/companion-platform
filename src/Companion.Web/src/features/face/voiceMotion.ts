import { clamp, lerp } from "./faceModel.ts";
import { silentSpeech } from "./speechModel.ts";
import type { SpeechFrame } from "./speechModel.ts";

// Browser speech synthesis exposes boundaries, but not its audio waveform.
// This presentation estimate follows those boundaries when available.
export class VoiceMotion {
    private text = "";
    private started = 0;
    private index = 0;
    private active = false;
    private last = 0;
    private openness = 0;
    private spread = 0.65;

    start(text: string, now: number): void {
        this.text = text;
        this.started = now;
        this.index = 0;
        this.active = true;
        this.last = now;
    }

    boundary(index: number, now: number): void {
        if (!this.active || !Number.isInteger(index) || index < 0 || index >= this.text.length) return;
        this.index = index;
        this.started = now;
    }

    end(): void {
        this.active = false;
    }

    reset(): void {
        this.active = false;
        this.text = "";
        this.openness = 0;
        this.spread = 0.65;
    }

    sample(now: number): SpeechFrame {
        const dt = clamp(now - this.last, 0, 100);
        this.last = now;
        const index = this.index + Math.floor(Math.max(0, now - this.started) / 72);
        const char = this.active ? this.text[index] ?? "" : "";
        const vowel = /[аеєиіїоуюяaeiouy]/iu.test(char);
        const round = /[оуюоou]/iu.test(char);
        const voiced = /[\p{L}\p{N}]/u.test(char);
        const target = voiced ? (vowel ? 0.72 : 0.28) : 0;
        const blend = 1 - Math.exp(-dt / (target > this.openness ? 42 : 75));
        this.openness = lerp(this.openness, target, blend);
        this.spread = lerp(this.spread, round ? 0.22 : vowel ? 0.85 : 0.62, 1 - Math.exp(-dt / 65));
        if (this.openness < 0.075) return silentSpeech;
        return { openness: this.openness, shape: "wide", spread: this.spread };
    }
}
