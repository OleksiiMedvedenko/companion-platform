// Things only a person can see. Nothing here sends a command.
export const ownChecks = ["looks", "lift", "drowsy", "sleep"] as const;
export type OwnCheck = (typeof ownChecks)[number];
export type OwnResults = Partial<Record<OwnCheck, boolean>>;
export type OwnTexts = Record<OwnCheck, { title: string; about: string }>;

export function ownSummary(texts: OwnTexts, words: { yes: string; no: string }, results: OwnResults): string[] {
    return ownChecks.flatMap((id) => {
        const seen = results[id];
        return seen === undefined ? [] : [`${texts[id].title}: ${seen ? words.yes : words.no}`];
    });
}
