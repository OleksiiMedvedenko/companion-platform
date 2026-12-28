import { useState } from "react";
import { hubMessages } from "../../localization/hubMessages";
import type { Locale } from "../../localization/messages";
import { testMessages } from "../../localization/testMessages";
import type { TestMessages } from "../../localization/testMessages";
import { ownChecks, ownSummary } from "./ownChecks";
import type { OwnResults } from "./ownChecks";
import { dailyIds, testIds } from "./robotTests";
import type { TestId, TestsSnapshot } from "./robotTests";
import { TestCardView } from "./TestCardView";
import { TrialPanel } from "./TrialPanel";
import { activityText, nextText, summaryText } from "./testTexts";

const rare = ["photo", "head"] as const;

function Summary({ snapshot, t, locale, own }: { snapshot: TestsSnapshot; t: TestMessages; locale: Locale; own: string[] }) {
    const [copy, setCopy] = useState<{ text: string; done: boolean } | null>(null);
    // The time belongs to the last finished test, not to the last screen refresh.
    const [finished, setFinished] = useState(() => new Date());
    const results = testIds.map((id) => snapshot.cards[id].result);
    const [seen, setSeen] = useState(results);
    if (results.some((result, index) => result !== seen[index])) {
        setSeen(results);
        setFinished(new Date());
    }
    const text = [summaryText(t, locale, snapshot, finished), ...own].filter(Boolean).join("\n");
    const copyText = async () => {
        if (!text) return;
        try { await navigator.clipboard.writeText(text); setCopy({ text, done: true }); }
        catch { setCopy({ text, done: false }); }
    };
    return (
        <section className="test-summary" aria-labelledby="summary-title">
            <h3 id="summary-title">{t.summary}</h3>
            {text ? <pre tabIndex={0} aria-labelledby="summary-title">{text}</pre> : <p className="muted">{t.summaryEmpty}</p>}
            {text && <button onClick={() => void copyText()}>{t.copy}</button>}
            <span role="status" className="small">{copy && copy.text === text ? (copy.done ? t.copied : t.copyFailed) : null}</span>
        </section>
    );
}

type Props = {
    locale: Locale; tests: TestsSnapshot; run: (id: TestId) => void; runDaily: () => void;
    own: OwnResults; setOwn: (own: OwnResults) => void;
};

export function ChecksPage({ locale, tests, run, runDaily, own, setOwn }: Props) {
    const t = testMessages[locale], hub = hubMessages[locale];
    const [rareOpen, setRareOpen] = useState(false);
    const waiting = tests.running !== null || tests.stop === "sending";
    const activity = activityText(t, tests);
    const simulated = tests.status?.simulated ?? null;
    // A running or failed check is never hidden.
    const showRare = rareOpen || rare.some((id) => tests.running === id || tests.cards[id].result?.outcome === "failed");
    const card = (id: TestId) => <TestCardView key={id} id={id} snapshot={tests} locale={locale} run={run} />;
    return (
        <div className="robot-tests">
            <div className="test-guide">
                <p>{simulated === null ? t.unknownNote : simulated ? t.simulatorNote : t.realNote}</p>
                {/* Hidden rather than removed, so that nothing moves under the pointer. */}
                <p data-hidden={tests.running !== null}><strong>{nextText(t, tests)}</strong></p>
                {activity && <p className="muted">{activity}</p>}
            </div>
            {tests.status?.connected && (
                <div className="run-all">
                    <button className="primary" aria-disabled={waiting} onClick={() => { if (!waiting) runDaily(); }}>
                        {tests.all ? t.running : t.runAll}
                    </button>
                    <span className="muted small">{simulated ? t.runAllHint : t.runAllRobot}</span>
                </div>
            )}
            <section className="panel" aria-labelledby="checks-daily">
                <h2 id="checks-daily">{hub.daily}</h2>
                <p className="muted">{hub.dailyHint}</p>
                <div className="test-grid">{dailyIds.map(card)}</div>
            </section>
            <section className="panel" aria-labelledby="checks-new">
                <h2 id="checks-new">{hub.fresh}</h2>
                <p className="muted">{hub.freshHint}</p>
                <div className="test-grid">
                    {ownChecks.map((id) => (
                        <article key={id} className="test-card" aria-labelledby={`own-${id}`}
                            data-outcome={own[id] === undefined ? undefined : own[id] ? "passed" : "failed"}>
                            <h3 id={`own-${id}`}>{hub.own[id].title}</h3>
                            <p className="muted">{hub.own[id].about}</p>
                            <div className="segmented">
                                {([true, false] as const).map((seen) => (
                                    <button key={String(seen)} aria-pressed={own[id] === seen}
                                        aria-label={`${hub.own[id].title}: ${seen ? hub.seen : hub.notSeen}`}
                                        onClick={() => setOwn({ ...own, [id]: own[id] === seen ? undefined : seen })}>
                                        {seen ? hub.seen : hub.notSeen}
                                    </button>
                                ))}
                            </div>
                        </article>
                    ))}
                </div>
            </section>
            <details className="panel" open={showRare} onToggle={(event) => setRareOpen(event.currentTarget.open)}>
                <summary>{hub.rare}</summary>
                <p className="muted">{hub.rareHint}</p>
                <div className="test-grid">{rare.map(card)}</div>
            </details>
            {simulated !== true && <TrialPanel locale={locale} />}
            <Summary snapshot={tests} t={t} locale={locale} own={ownSummary(hub.own, { yes: hub.seen, no: hub.notSeen }, own)} />
        </div>
    );
}
