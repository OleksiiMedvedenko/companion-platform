import { testMessages } from "../../localization/testMessages";
import type { Locale } from "../../localization/messages";
import { blocker, capabilityOf, isAlive } from "./robotTests";
import type { TestId, TestsSnapshot } from "./robotTests";
import { fill, resultText } from "./testTexts";

const photoEnds = { expired: "photoExpired", stopped: "photoStopped", removed: "photoRemoved" } as const;

export function TestCardView({ id, snapshot, locale, run }: { id: TestId; snapshot: TestsSnapshot; locale: Locale; run: (id: TestId) => void }) {
    const t = testMessages[locale];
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
