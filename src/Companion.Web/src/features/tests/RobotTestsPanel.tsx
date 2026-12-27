import { useEffect, useState } from "react";
import type { Locale } from "../../localization/messages";
import { testMessages } from "../../localization/testMessages";
import type { TestMessages } from "../../localization/testMessages";
import { blocker, capabilityOf, isAlive, testIds } from "./robotTests";
import type { TestId, TestsSnapshot } from "./robotTests";
import { activityText, fill, linkText, nextText, resultText, summaryText } from "./testTexts";
import { useRobotTests } from "./useRobotTests";
import "./robotTests.css";

const stopTexts = { idle: "stopHint", sending: "stopSending", stopped: "stopStopped", nothing: "stopNothing", unconfirmed: "stopUnconfirmed", cameraUnsure: "stopCameraUnsure" } as const;
const photoEnds = { expired: "photoExpired", stopped: "photoStopped", removed: "photoRemoved" } as const;

function ModeIcon({ simulated }: { simulated: boolean | null }) {
    return (
        <svg className="mode-icon" viewBox="0 0 32 32" aria-hidden="true">
            {simulated === true ? (
                <path d="M4 6h24v16H4zM11 27h10M16 22v5M12 11l-3 3 3 3M20 11l3 3-3 3" />
            ) : simulated === false ? (
                <path d="M7 10h18v13H7zM16 10V5M12 15v3M20 15v3M4 14v5M28 14v5M12 27h8" />
            ) : <path d="M12 12a4 4 0 1 1 5.5 3.7c-1.1.5-1.5 1.2-1.5 2.8M16 23v.5" />}
        </svg>
    );
}

function Card({ id, snapshot, t, locale, run }: {
    id: TestId; snapshot: TestsSnapshot; t: TestMessages; locale: Locale; run: (id: TestId) => void;
}) {
    const { cards, running, photo, photoEnd, status } = snapshot;
    const { steps, seconds, result } = cards[id];
    const text = t.tests[id];
    const active = running === id;
    const blocked = blocker(snapshot, id);
    const alive = id === "alive" && isAlive(status);
    const minutes = alive && status ? Math.ceil((capabilityOf(status, "idleMotion")?.secondsLeft ?? 0) / 60) : null;
    const waiting = running !== null || snapshot.stop === "sending" || blocked !== null;
    const touching = active && steps.some((step) => step.id === "touch" && step.state === "active");
    return (
        <article className="test-card" aria-labelledby={`test-${id}`} data-outcome={active ? "running" : result?.outcome}>
            <h3 id={`test-${id}`}>{text.title}</h3>
            <p className="muted">{text.about}</p>
            {/* aria-disabled keeps keyboard focus on the button while the test runs. */}
            <button className="primary test-run" aria-disabled={waiting} aria-describedby={blocked ? `blocked-${id}` : undefined}
                aria-label={result && !active && id !== "alive" ? `${t.again}: ${text.title}` : undefined}
                onClick={() => { if (!waiting) run(id); }}>
                {active ? t.running : alive ? t.aliveButtonOff : id !== "alive" && result ? t.again : text.button}
            </button>
            {blocked && !active && (
                <p id={`blocked-${id}`} className="muted small">
                    {blocked === "unsupported" ? `${t.problems.unsupported.what} ${t.problems.unsupported.next}` : t.notYet}
                </p>
            )}
            {alive && minutes !== null && <p className="touch-call">{fill(t.aliveLeft, { n: minutes })}</p>}
            {touching && <p className="touch-call">{status?.simulated ? t.touchSimulator : t.touchRobot}</p>}
            {steps.length > 0 && (
                <ol className="test-steps">
                    {steps.map((step) => (
                        <li key={step.id} data-state={step.state} aria-current={step.state === "active" ? "step" : undefined}>
                            <span>{t.steps[step.id]}</span>
                            {step.state === "active" && seconds !== null && <strong>{fill(t.seconds, { n: seconds })}</strong>}
                        </li>
                    ))}
                </ol>
            )}
            <div role="status" className="test-result">
                {result && !(id === "alive" && result.outcome === "passed" && result.facts.alive !== alive) && (
                    <>
                        <strong>{t[result.outcome]}</strong>
                        <p>{resultText(t, locale, id, result)}</p>
                        {result.outcome === "failed" && <p className="muted">{t.problems[result.problem].next}</p>}
                    </>
                )}
            </div>
            {id === "photo" && photo && (
                <figure className="test-photo">
                    <img src={photo.url} width={320} height={240} alt={t.photoAlt} />
                    <figcaption>{fill(t.photoLeft, { n: photo.secondsLeft })}</figcaption>
                </figure>
            )}
            {id === "photo" && !photo && photoEnd && <p className="muted small">{t[photoEnds[photoEnd]]}</p>}
            {id === "photo" && status?.simulated && <p className="muted small fault-keys">{t.faultKeys}</p>}
        </article>
    );
}

function Summary({ snapshot, t, locale }: { snapshot: TestsSnapshot; t: TestMessages; locale: Locale }) {
    const [copy, setCopy] = useState<{ text: string; done: boolean } | null>(null);
    // The time belongs to the last finished test, not to the last screen refresh.
    const [finished, setFinished] = useState(() => new Date());
    const results = testIds.map((id) => snapshot.cards[id].result);
    const [seen, setSeen] = useState(results);
    if (results.some((result, index) => result !== seen[index])) {
        setSeen(results);
        setFinished(new Date());
    }
    const text = summaryText(t, locale, snapshot, finished);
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

export function RobotTestsPanel({ locale }: { locale: Locale }) {
    const t = testMessages[locale];
    const { snapshot, run, runAll, stop } = useRobotTests();
    const { status, running } = snapshot;
    // Taken from the Host only. Without a current answer the page does not guess.
    const simulated = status?.simulated ?? null;
    const mode = simulated === null ? "unknown" : simulated ? "simulator" : "real";
    const stoppable = running !== null || snapshot.photo !== null;
    const active = running && snapshot.cards[running].steps.find((step) => step.state === "active");
    const progress = running && active
        ? active.id === "touch" ? (simulated ? t.touchSimulator : t.touchRobot) : `${t.tests[running].title}: ${t.steps[active.id]}…`
        : null;
    const waiting = running !== null || snapshot.stop === "sending";
    const activity = activityText(t, snapshot);
    useEffect(() => {
        if (!stoppable) return;
        const escape = (event: KeyboardEvent) => { if (event.key === "Escape") stop(); };
        window.addEventListener("keydown", escape);
        return () => window.removeEventListener("keydown", escape);
    });
    return (
        <section className="panel robot-tests" aria-labelledby="tests-title" data-mode={mode}>
            <h2 id="tests-title">{t.title}</h2>
            <p className="muted">{t.hint}</p>
            <div className="test-bar">
                <div className="test-mode">
                    <ModeIcon simulated={simulated} />
                    <div>
                        <strong>{t[mode]}</strong>
                        <span className="link-state" data-connected={status?.connected === true} role="status">{linkText(t, snapshot)}</span>
                    </div>
                </div>
                <button className="big-stop" onClick={stop} aria-describedby="stop-state">{t.stop}</button>
                <p id="stop-state" role="status" className="stop-state" data-state={running ? "running" : snapshot.stop}>{progress ?? t[stopTexts[snapshot.stop]]}</p>
            </div>
            <div className="test-guide">
                <p>{mode === "simulator" ? t.simulatorNote : mode === "real" ? t.realNote : t.unknownNote}</p>
                {/* Hidden rather than removed, so that nothing moves under the pointer. */}
                <p data-hidden={running !== null}><strong>{nextText(t, snapshot)}</strong></p>
                {activity && <p className="muted">{activity}</p>}
            </div>
            {simulated && status?.connected && (
                <div className="run-all">
                    <button className="primary" aria-disabled={waiting} onClick={() => { if (!waiting) runAll(); }}>
                        {snapshot.all ? t.running : t.runAll}
                    </button>
                    <span className="muted small">{t.runAllHint}</span>
                </div>
            )}
            <div className="test-grid">
                {([...testIds, "alive"] as const).map((id) => <Card key={id} id={id} snapshot={snapshot} t={t} locale={locale} run={run} />)}
            </div>
            <section className="test-later" aria-labelledby="later-title">
                <h3 id="later-title">{t.laterTitle}</h3>
                <ul>
                    {(["speaker", "microphone"] as const).map((name) => <li key={name}>{t[name]}</li>)}
                </ul>
            </section>
            <Summary snapshot={snapshot} t={t} locale={locale} />
        </section>
    );
}
