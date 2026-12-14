import { useEffect, useState } from "react";
import { ExpressionLab } from "../features/face/ExpressionLab";
import { useHostState } from "../features/host/useHostState";
import { HostStatus } from "../features/host/HostStatus";
import { messages } from "../localization/messages";
import type { Locale } from "../localization/messages";

export function App() {
    const [locale, setLocale] = useState<Locale>("en-US");
    const [view, setView] = useState<"live" | "lab">("live");
    const host = useHostState(view === "live");
    const t = messages[locale];
    useEffect(() => {
        document.documentElement.lang = locale;
    }, [locale]);
    return (
        <div className="shell">
            <header className="topbar">
                <div className="brand">
                    <div className="brand-mark" aria-hidden="true"><i /><i /></div>
                    <div>
                        <strong>Companion<span> Studio</span></strong>
                        <small>LOCAL FIRST / v0.1</small>
                    </div>
                </div>
                <label className="locale">
                    <span className="sr-only">{t.language}</span>
                    <select
                        value={locale}
                        onChange={(event) => {
                            const value = event.target.value;
                            if (value === "en-US" || value === "pl-PL" || value === "uk-UA") setLocale(value);
                        }}
                    >
                        <option value="en-US">English</option>
                        <option value="pl-PL">Polski</option>
                        <option value="uk-UA">Українська</option>
                    </select>
                </label>
            </header>
            <main>
                <div className="intro">
                    <p className="eyebrow">I-005.4 / LIVE SIMULATION</p>
                    <h1>{t.title}</h1>
                    <p>{t.subtitle}</p>
                </div>
                <nav className="studio-views" aria-label={t.views}>
                    <button aria-pressed={view === "live"} onClick={() => setView("live")}>{t.live}</button>
                    <button aria-pressed={view === "lab"} onClick={() => setView("lab")}>{t.lab}</button>
                </nav>
                {view === "live" ? <HostStatus t={t} host={host} /> : <ExpressionLab t={t} />}
            </main>
            <footer>
                <span>COMPANION PLATFORM / DEVELOPMENT</span>
                <span>{t.next}</span>
            </footer>
        </div>
    );
}
