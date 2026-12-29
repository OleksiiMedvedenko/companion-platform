import type { RobotReport } from "../../contracts/physicalDevice.ts";
import type { Locale } from "../../localization/messages.ts";

type Lines = Record<"annoyed" | "offended", readonly string[]>;
// Said by the voice of the PC when the robot had too much petting. Short, no names, no gender.
export const remarks: Record<Locale, Lines> = {
    "uk-UA": {
        annoyed: ["Досить, я вже блищу.", "Ще трохи, і протреш мене до дірки.", "Я не лампа, бажань не виконую.", "Цікаво, а чайник ти теж так гладиш?",
            "Далі погладжування за тарифом.", "Моя голова не сенсорний екран. Ну, майже.", "Ніжність прийнято. Черга переповнена."],
        offended: ["Усе, мене немає вдома.", "Перерва. Мій антистрес скінчився.", "Розмовляй поки що з чайником.", "Я дивлюся в інший бік. Це не випадково."],
    },
    "pl-PL": {
        annoyed: ["Wystarczy, już się błyszczę.", "Jeszcze trochę i przetrzesz mnie na wylot.", "Nie jestem lampą, życzeń nie spełniam.", "Czajnik też tak głaszczesz?",
            "Dalsze głaskanie według cennika.", "Moja głowa to nie ekran dotykowy. No, prawie.", "Czułość przyjęta. Kolejka pełna."],
        offended: ["Koniec, nie ma mnie w domu.", "Przerwa. Mój antystres się skończył.", "Porozmawiaj na razie z czajnikiem.", "Patrzę w drugą stronę. To nie przypadek."],
    },
    "en-US": {
        annoyed: ["Enough, I am shiny already.", "A bit more and you will rub a hole in me.", "I am not a lamp, I grant no wishes.", "Do you pet the kettle like this too?",
            "Further petting is billed by the minute.", "My head is not a touch screen. Well, almost.", "Affection received. The queue is full."],
        offended: ["That is it, I am not at home.", "Break time. My patience has run out.", "Go and talk to the kettle for now.", "I am looking the other way. That is no accident."],
    },
};
export const quietMs = 40000; // between two remarks

// Decides if a report of the robot deserves a remark. Not every time, never the same twice in a row.
export class Grumbler {
    private pets: number | null = null;
    private saidAt = -Infinity;
    private feeling: RobotReport["feeling"] = "pleased";
    private last = "";
    private readonly random: () => number;

    constructor(random: () => number = Math.random) { this.random = random; }

    follow(report: RobotReport | null, allowed: boolean, locale: Locale, now: number): string | null {
        if (!report) { this.pets = null; return null; }
        const petted = this.pets !== null && report.pets > this.pets;
        const worse = report.feeling !== this.feeling;
        this.pets = report.pets;
        this.feeling = report.feeling;
        const { feeling } = report;
        if (!allowed || !petted || (feeling !== "annoyed" && feeling !== "offended") || now - this.saidAt < quietMs) return null;
        if (!worse && this.random() < .5) return null; // the first time always
        const lines = remarks[locale][feeling].filter((line) => line !== this.last);
        this.last = lines[Math.min(lines.length - 1, Math.floor(this.random() * lines.length))]!;
        this.saidAt = now;
        return this.last;
    }
}

const key = "companion.remarks";
export function loadRemarks(): boolean {
    try { return window.localStorage.getItem(key) !== "off"; } catch { return true; }
}
export function saveRemarks(on: boolean): void {
    try { window.localStorage.setItem(key, on ? "on" : "off"); } catch { /* Storage may be blocked. */ }
}
