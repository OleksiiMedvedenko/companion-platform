import { useEffect, useState } from "react";
import { PhysicalDevicePanel } from "../features/device/PhysicalDevicePanel";
import { physicalMessages } from "../localization/physicalMessages";
import { ExpressionLab } from "../features/face/ExpressionLab";
import { useHostState } from "../features/host/useHostState";
import { HostStatus } from "../features/host/HostStatus";
import { DialogPanel } from "../features/dialog/DialogPanel";
import { useDialog } from "../features/dialog/useDialog";
import { dialogGeneration } from "../features/dialog/dialogSession";
import { dialogMessages } from "../localization/dialogMessages";
import { testMessages } from "../localization/testMessages";
import { RobotTestsPanel } from "../features/tests/RobotTestsPanel";
import { messages } from "../localization/messages";
import type { Locale } from "../localization/messages";

// "#tests" opens the tests directly, in Ukrainian unless the link names a language.
const testsLink = /^#tests(?:\/(en-US|pl-PL|uk-UA))?$/.exec(window.location.hash);
const testsLocale = (testsLink?.[1] ?? "uk-UA") as Locale;

export function App() {
    const [locale, setLocale] = useState<Locale>(testsLink ? testsLocale : "en-US");
    const [view, setView] = useState<"live" | "lab" | "physical" | "tests">(testsLink ? "tests" : "live");
    const host = useHostState(view === "live");
    const t = messages[locale];
    const online = host.status === "online" && host.state !== null;
    const generation = view === "live" && online && !host.localHold
        ? dialogGeneration(host.state) : null;
    const dialog = useDialog(generation);
    const liveHost: typeof host = {
        ...host,
        submit: (type, zone) => {
            if (type.startsWith("control.")) dialog.cancel();
            return host.submit(type, zone);
        },
    };
    useEffect(() => {
        document.documentElement.lang = locale;
    }, [locale]);
    useEffect(() => {
        // Reloading keeps the tests view open. No test starts by itself.
        const { pathname, search, hash } = window.location;
        if (view === "tests") window.history.replaceState(null, "", `${pathname}${search}#tests/${locale}`);
        else if (hash.startsWith("#tests")) window.history.replaceState(null, "", pathname + search);
    }, [view, locale]);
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
                    <h1>{t.title}</h1>
                    <p>{t.subtitle}</p>
                </div>
                <nav className="studio-views" aria-label={t.views}>
                    <button aria-pressed={view === "live"} onClick={() => setView("live")}>{t.live}</button>
                    <button aria-pressed={view === "physical"} onClick={() => { dialog.clear(); setView("physical"); }}>{physicalMessages[locale].tab}</button>
                    <button aria-pressed={view === "tests"} onClick={() => { dialog.clear(); setView("tests"); }}>{testMessages[locale].tab}</button>
                    <button aria-pressed={view === "lab"} onClick={() => { dialog.clear(); setView("lab"); }}>{t.lab}</button>
                </nav>
                {view === "live" ? (
                    <>
                        <HostStatus t={t} host={liveHost}
                            dialogueExpression={generation === null ? null : dialog.expression}
                            readSpeech={generation === null ? undefined : dialog.readSpeech} />
                        <DialogPanel t={dialogMessages[locale]} dialog={dialog}
                            allowed={generation !== null && !host.pending} online={online} />
                    </>
                ) : view === "physical" ? <PhysicalDevicePanel locale={locale} />
                    : view === "tests" ? <RobotTestsPanel locale={locale} /> : <ExpressionLab t={t} />}
            </main>
            <footer>
                <span>COMPANION PLATFORM / DEVELOPMENT</span>
                <span>{t.next}</span>
            </footer>
        </div>
    );
}
