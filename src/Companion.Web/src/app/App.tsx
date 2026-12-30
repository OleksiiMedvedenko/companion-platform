import { useEffect, useState } from "react";
import { DialogPanel } from "../features/dialog/DialogPanel";
import { dialogGeneration } from "../features/dialog/dialogSession";
import { useDialog } from "../features/dialog/useDialog";
import { usePhysicalDevice } from "../features/device/usePhysicalDevice";
import { EmotionsPage } from "../features/face/EmotionsPage";
import { useHostState } from "../features/host/useHostState";
import { CharacterPage } from "../features/hub/CharacterPage";
import { HomePage } from "../features/hub/HomePage";
import { loadLook, saveLook } from "../features/hub/look";
import type { Look } from "../features/hub/look";
import { MovesPage } from "../features/hub/MovesPage";
import { Nav } from "../features/hub/Nav";
import { pageHash, parseHash, preferredLocale } from "../features/hub/pages";
import type { Page } from "../features/hub/pages";
import { RobotBar } from "../features/hub/RobotBar";
import { loadRemarks, saveRemarks } from "../features/hub/remarks";
import { SettingsPage } from "../features/hub/SettingsPage";
import { useRemarks } from "../features/hub/useRemarks";
import { ChecksPage } from "../features/tests/ChecksPage";
import type { OwnResults } from "../features/tests/ownChecks";
import { useRobotTests } from "../features/tests/useRobotTests";
import { dialogMessages } from "../localization/dialogMessages";
import { hubMessages } from "../localization/hubMessages";
import { messages } from "../localization/messages";
import type { Locale } from "../localization/messages";
import "../features/hub/hub.css";
import "../features/tests/robotTests.css";

const opened = parseHash(window.location.hash);

export function App() {
    const [locale, setLocale] = useState<Locale>(opened?.locale ?? preferredLocale(navigator.languages));
    const [page, setPage] = useState<Page>(opened?.page ?? "home");
    const [look, setLook] = useState(loadLook);
    const [remarks, setRemarks] = useState(loadRemarks);
    const [own, setOwn] = useState<OwnResults>({});
    const session = useHostState(true);
    const device = usePhysicalDevice(look);
    const tests = useRobotTests();
    const t = messages[locale], hub = hubMessages[locale];
    const online = session.status === "online" && session.state !== null;
    const generation = page === "chat" && online && !session.localHold ? dialogGeneration(session.state) : null;
    const dialog = useDialog(generation, device.voice);
    const hushRemarks = useRemarks(remarks && !session.localHold, dialog.pending || dialog.status === "speaking" || tests.snapshot.running !== null,
        device.status, locale, device.voice);
    const host: typeof session = {
        ...session,
        submit: (type, zone) => {
            if (type.startsWith("control.")) { dialog.cancel(); hushRemarks(); }
            return session.submit(type, zone);
        },
    };
    // One Stop: the robot, a running check, and everything the PC plays or shows.
    const stop = () => {
        device.cancelFaces();
        tests.stop();
        if (device.pending) void device.submit("stop");
        dialog.cancel();
        hushRemarks();
        void session.submit("control.stop");
    };
    const clearDialog = dialog.clear;
    const open = (next: Page) => {
        if (page === "chat" && next !== "chat") clearDialog();
        setPage(next);
        window.scrollTo(0, 0);
    };
    const change = (next: Look) => { setLook(next); saveLook(next); };

    useEffect(() => { document.documentElement.lang = locale; }, [locale]);
    useEffect(() => {
        // Reloading keeps the page and the language. Nothing starts by itself.
        const { pathname, search } = window.location;
        window.history.replaceState(null, "", pathname + search + pageHash(page, locale));
    }, [page, locale]);
    useEffect(() => {
        const follow = () => {
            const target = parseHash(window.location.hash);
            if (!target) return;
            if (target.page !== "chat") clearDialog();
            setPage(target.page);
            if (target.locale) setLocale(target.locale);
        };
        window.addEventListener("hashchange", follow);
        return () => window.removeEventListener("hashchange", follow);
    });

    return (
        <div className="hub">
            <aside className="hub-side">
                <div className="brand">
                    <div className="brand-mark" aria-hidden="true"><i /><i /></div>
                    <strong>Companion<span> Studio</span></strong>
                </div>
                <Nav t={hub} page={page} open={open} />
            </aside>
            <div className="hub-body">
                <RobotBar t={hub} locale={locale} tests={tests.snapshot} device={device} host={host} stop={stop} />
                <main>
                    <h1>{hub.pages[page]}</h1>
                    {page === "home" && <HomePage t={hub} locale={locale} look={look} tests={tests.snapshot} device={device} host={host} open={open} />}
                    {page === "chat" && <DialogPanel t={dialogMessages[locale]} hub={hub} device={device} text={t} dialog={dialog} look={look} active={generation !== null}
                        allowed={generation !== null && !host.pending} />}
                    {page === "emotions" && <EmotionsPage t={hub} locale={locale} look={look} device={device} open={open} />}
                    {page === "moves" && <MovesPage t={hub} locale={locale} tests={tests.snapshot} run={tests.run} device={device} />}
                    {page === "checks" && <ChecksPage locale={locale} tests={tests.snapshot} run={tests.run} runDaily={tests.runDaily} own={own} setOwn={setOwn} />}
                    {page === "character" && <CharacterPage t={hub} text={t} dialog={dialogMessages[locale]} online={online} locale={locale} look={look} change={change}
                        remarks={remarks} setRemarks={(on) => { setRemarks(on); saveRemarks(on); }} />}
                    {page === "settings" && <SettingsPage t={hub} locale={locale} setLocale={setLocale} look={look} device={device} host={host} />}
                </main>
            </div>
        </div>
    );
}
