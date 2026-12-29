import type { RobotReport } from "../../contracts/physicalDevice.ts";
import type { Locale } from "../../localization/messages.ts";

export type Grudge = "annoyed" | "offended";
type Lines = Record<Grudge, readonly string[]>;
// The language model writes the remarks. These are for the times when it is late, off or wrong.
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
    private said: string[] = [];
    private readonly stock = new Map<string, string>(); // written ahead, one for each language and feeling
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
        const lines = remarks[locale][feeling].filter((line) => line !== this.said.at(-1));
        const line = this.stock.get(locale + feeling) ?? lines[Math.min(lines.length - 1, Math.floor(this.random() * lines.length))]!;
        this.stock.delete(locale + feeling);
        this.said = [...this.said, line].slice(-5);
        this.saidAt = now;
        return line;
    }

    // What the model should write now. From the first petting on, because it needs a few seconds.
    wants({ feeling, pets }: Pick<RobotReport, "feeling" | "pets">, locale: Locale): { feeling: Grudge; said: string[] } | null {
        const soon: Grudge[] = pets === 0 ? [] : feeling === "offended" ? ["offended"] : feeling === "annoyed" ? ["annoyed", "offended"] : ["annoyed"];
        const missing = soon.find((item) => !this.stock.has(locale + item));
        return missing ? { feeling: missing, said: this.said } : null;
    }

    keep(feeling: Grudge, locale: Locale, line: string): void { this.stock.set(locale + feeling, line); }
}

export async function writeRemark(locale: Locale, feeling: Grudge, said: string[], signal: AbortSignal): Promise<string | null> {
    const response = await fetch("/api/remark", {
        method: "POST", cache: "no-store", signal, headers: { "Content-Type": "application/json" }, body: JSON.stringify({ locale, feeling, said }),
    });
    if (response.status !== 200) return null;
    const body: unknown = await response.json();
    return typeof body === "object" && body !== null && "text" in body && typeof body.text === "string" && body.text.length <= 110 ? body.text : null;
}

const key = "companion.remarks";
// Off until the owner wants it: speech is a later stage.
export function loadRemarks(): boolean {
    try { return window.localStorage.getItem(key) === "on"; } catch { return false; }
}
export function saveRemarks(on: boolean): void {
    try { window.localStorage.setItem(key, on ? "on" : "off"); } catch { /* Storage may be blocked. */ }
}
