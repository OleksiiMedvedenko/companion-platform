import { useEffect, useState } from "react";
import { ExpressionLab } from "../features/face/ExpressionLab";
import { HostStatus } from "../features/host/HostStatus";
import type { Locale } from "../localization/messages";
import { messages } from "../localization/messages";

export function App() {
    const [locale, setLocale] = useState<Locale>("en-US");
    const t = messages[locale];
    useEffect(() => {
        document.documentElement.lang = locale;
    }, [locale]);
    return (
        <div className="shell">
            <header className="topbar">
                <div className="brand">
                    <div className="brand-mark" aria-hidden="true">
                        <i />
                        <i />
                    </div>
                    <div>
                        <strong>
                            Companion<span> Studio</span>
                        </strong>
                        <small>LOCAL FIRST / v0.1</small>
                    </div>
                </div>
                <label className="locale">
                    <span className="sr-only">{t.language}</span>
                    <select
                        value={locale}
                        onChange={(event) => {
                            const value = event.target.value;
                            if (
                                value === "en-US" ||
                                value === "pl-PL" ||
                                value === "uk-UA"
                            )
                                setLocale(value);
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
                    <p className="eyebrow">I-005.2 / EXPRESSIVE FACE</p>
                    <h1>{t.title}</h1>
                    <p>{t.subtitle}</p>
                </div>
                <ExpressionLab t={t} />
                <HostStatus t={t} />
            </main>
            <footer>
                <span>COMPANION PLATFORM / DEVELOPMENT</span>
                <span>{t.next}</span>
            </footer>
        </div>
    );
}
