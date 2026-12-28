import { useEffect, useRef, useState } from "react";
import type { Locale } from "../../localization/messages";
import { numbered, trialMessages } from "../../localization/trialMessages";
import { parseTrial, timeText } from "./trial";
import type { TrialStatus } from "./trial";

async function ask(action: "status" | "start" | "end"): Promise<TrialStatus | null> {
    try {
        const response = await fetch("/api/trial/" + action, {
            method: action === "status" ? "GET" : "POST", cache: "no-store", redirect: "error", signal: AbortSignal.timeout(3000),
            headers: { Accept: "application/json", "X-Companion-Studio": "1" },
        });
        return response.ok || response.status === 409 ? parseTrial(await response.json()) : null;
    } catch { return null; }
}

// Shows the next single step of a trial. The buttons only start and end the reading.
export function TrialPanel({ locale }: { locale: Locale }) {
    const t = trialMessages[locale];
    const [trial, setTrial] = useState<TrialStatus | null>(null);
    const [failed, setFailed] = useState(false);
    const alive = useRef(true);
    const running = trial?.running === true;
    useEffect(() => {
        alive.current = true;
        const read = () => void ask("status").then((next) => { if (alive.current && next) setTrial(next); });
        read();
        const timer = running ? window.setInterval(read, 1000) : undefined;
        return () => { alive.current = false; window.clearInterval(timer); };
    }, [running]);
    const act = async (action: "start" | "end") => {
        const next = await ask(action);
        if (next) setTrial(next);
        setFailed(next === null);
    };
    const step = trial?.step ?? null;
    const place = step ? numbered.indexOf(step) + 1 : 0;
    return (
        <details className="panel trial" open={running || undefined}>
            <summary>{t.title}</summary>
            <p className="muted">{t.hint}</p>
            <button className={running ? undefined : "primary"} onClick={() => void act(running ? "end" : "start")}>{running ? t.end : t.start}</button>
            <div role="status" className="trial-step" data-step={step ?? undefined}>
                {place > 0 && <span className="muted small">{t.place.replace("{n}", String(place)).replace("{all}", String(numbered.length))}</span>}
                {step ? <p><strong>{t.steps[step]}</strong></p> : running ? <p>{t.waiting}</p> : null}
                {failed && <p>{t.failed}</p>}
            </div>
            {running && trial.secondsLeft !== null && <p className="muted small">{t.left} {timeText(trial.secondsLeft)}</p>}
        </details>
    );
}
