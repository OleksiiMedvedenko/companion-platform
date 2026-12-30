import { useEffect, useState } from "react";
import type { MemoryState } from "../../contracts/memory";
import type { MemoryMessages } from "../../localization/memoryMessages";
import { confirmFact, forgetAll, forgetFact, readMemory, switchMemory } from "../../services/memoryApi";
import "./memory.css";

export function MemoryPanel({ t, online, locale }: { t: MemoryMessages; online: boolean; locale: string }) {
    const [memory, setMemory] = useState<MemoryState | null>(null);
    const [failed, setFailed] = useState(false);
    const [busy, setBusy] = useState(false);
    const [asking, setAsking] = useState(false);
    useEffect(() => {
        if (!online) return;
        const controller = new AbortController();
        const signal = AbortSignal.any([controller.signal, AbortSignal.timeout(3000)]);
        void readMemory(signal).then((value) => { if (!controller.signal.aborted) setMemory(value); })
            .catch(() => { if (!controller.signal.aborted) setMemory(null); });
        return () => controller.abort();
    }, [online]);
    const run = async (action: (signal: AbortSignal) => Promise<MemoryState>) => {
        setBusy(true);
        setFailed(false);
        try {
            setMemory(await action(AbortSignal.timeout(5000)));
        } catch {
            setFailed(true);
        } finally {
            setBusy(false);
            setAsking(false);
        }
    };
    const copy = () => {
        if (!memory) return;
        const url = URL.createObjectURL(new Blob([JSON.stringify(memory.facts, null, 2)], { type: "application/json" }));
        const link = document.createElement("a");
        link.href = url;
        link.download = "coco-memory.json";
        link.click();
        setTimeout(() => URL.revokeObjectURL(url), 1000);
    };
    const visible = online ? memory : null;
    return (
        <section className="panel memory" aria-labelledby="memory-title">
            <h2 id="memory-title">{t.title}</h2>
            <p className="muted small">{t.hint}</p>
            {!visible ? <p className="muted small">{t.missing}</p> : (
                <>
                    <label className="toggle">
                        <input type="checkbox" checked={visible.enabled} disabled={busy}
                            onChange={(event) => { const on = event.target.checked; void run((signal) => switchMemory(on, signal)); }} />
                        {t.on}
                    </label>
                    {visible.facts.length === 0 ? <p className="muted small">{t.empty}</p> : (
                        <>
                            <ul className="memory-list">
                                {[...visible.facts].reverse().map((fact) => (
                                    <li key={fact.id}>
                                        <div>
                                            <p>{fact.text}</p>
                                            <small className="muted">{new Date(fact.learnedAt).toLocaleDateString(locale)} · {t.said}: “{fact.source}”</small>
                                            {fact.pending && <p className="small"><strong>{t.pending}</strong></p>}
                                        </div>
                                        <div className="memory-actions">
                                            {fact.pending && <button disabled={busy} onClick={() => void run((signal) => confirmFact(fact.id, signal))}
                                                aria-label={`${t.confirm}: ${fact.text}`}>{t.confirm}</button>}
                                            <button disabled={busy} onClick={() => void run((signal) => forgetFact(fact.id, signal))}
                                                aria-label={`${t.forget}: ${fact.text}`}>{t.forget}</button>
                                        </div>
                                    </li>
                                ))}
                            </ul>
                            <div className="memory-actions">
                                {asking ? (
                                    <>
                                        <span className="small">{t.sure}</span>
                                        <button disabled={busy} onClick={() => void run(forgetAll)}>{t.yes}</button>
                                        <button disabled={busy} onClick={() => setAsking(false)}>{t.no}</button>
                                    </>
                                ) : (
                                    <>
                                        <button onClick={copy}>{t.save}</button>
                                        <button disabled={busy} onClick={() => setAsking(true)}>{t.forgetAll}</button>
                                    </>
                                )}
                            </div>
                            <p className="muted small">{t.session}</p>
                        </>
                    )}
                </>
            )}
            <p role="status" className="small">{failed ? t.failed : ""}</p>
        </section>
    );
}
