import { useEffect, useRef, useState } from "react";
import type { FormEvent } from "react";
import { isLocale, isMode, validText } from "../../contracts/dialog";
import type { DialogSettings } from "../../contracts/dialog";
import type { DialogMessages } from "../../localization/dialogMessages";
import type { useDialog } from "./useDialog";
import { RobotFace } from "../face/RobotFace";
import type { Look } from "../hub/look";
import type { messages } from "../../localization/messages";
import type { HubMessages } from "../../localization/hubMessages";
import { RobotFaces } from "../device/RobotFaces";
import type { usePhysicalDevice } from "../device/usePhysicalDevice";
import { VoicePanel } from "./VoicePanel";
import { PushToTalk } from "./PushToTalk";
import "./dialog.css";

const initialSettings: DialogSettings = { mode: "auto", tutorLocale: null, allowHumor: true, useContext: true };
type Props = {
    t: DialogMessages; text: (typeof messages)["en-US"]; dialog: ReturnType<typeof useDialog>; look: Look;
    active: boolean; allowed: boolean; hub: HubMessages; device: ReturnType<typeof usePhysicalDevice>;
};

export function DialogPanel({ t, text, dialog, look, active, allowed, hub, device }: Props) {
    const expression = (active ? dialog.expression : null) ?? "neutral";
    const [settings, setSettings] = useState(initialSettings);
    const [draft, setDraft] = useState("");
    const transcript = useRef<HTMLDivElement>(null);
    useEffect(() => {
        if (transcript.current) transcript.current.scrollTop = transcript.current.scrollHeight;
    }, [dialog.turns]);
    const canSend = allowed && !dialog.pending && validText(draft);
    const submit = (event: FormEvent<HTMLFormElement>) => {
        event.preventDefault();
        if (!canSend) return;
        const sent = draft;
        void dialog.send(sent, settings)?.then((accepted) => {
            if (accepted) setDraft((current) => current === sent ? "" : current);
        });
    };
    const notice = !allowed ? t.blocked : dialog.pending ? t.thinking : t[dialog.notice];
    return (
        <section className="panel dialogue-panel" aria-labelledby="dialog-title">
            <div className="section-heading">
                <div>
                    <h2 id="dialog-title" className="sr-only">{t.title}</h2>
                    <p className="muted">{t.hint}</p>
                </div>
                <span className="tag">LOCAL / GUEST</span>
            </div>
            <div className="dialog-grid">
                <div className="dialog-main">
                    <div className="dialog-transcript" ref={transcript} role="log" tabIndex={0} aria-label={t.title}>
                        {dialog.turns.length === 0 && <p className="muted">{t.empty}</p>}
                        {dialog.turns.map(({ request, result }) => (
                            <div key={request.correlationId} className="dialog-turn">
                                <div className="dialog-user"><strong>{t.you}</strong><p>{request.text}</p></div>
                                <div className="dialog-reply" lang={result.language.locale}>
                                    <strong>{t.companion}</strong><p>{result.text}</p>
                                    <small>{result.provider} · {result.language.locale} · {result.language.source === "tutor" ? t.tutorSource : t[result.language.source]} · {result.emotion}{result.outcome === "fallback" ? ` · ${t.fallback}` : ""}</small>
                                </div>
                            </div>
                        ))}
                    </div>
                    <form onSubmit={submit}>
                        <textarea aria-label={t.placeholder} placeholder={t.placeholder} value={draft} maxLength={600} rows={3} onChange={(event) => setDraft(event.target.value)} />
                        <div className="dialog-actions">
                            <small>{draft.length}/600</small>
                            <button type="submit" className="primary" disabled={!canSend}>{t.send}</button>
                            <button type="button" disabled={!dialog.pending} onClick={dialog.cancel}>{t.cancel}</button>
                            <button type="button" onClick={() => { dialog.clear(); setDraft(""); }}>{t.clear}</button>
                        </div>
                    </form>
                    <PushToTalk t={t} enabled={allowed && !dialog.pending && dialog.status !== "speaking"}
                        onText={(text) => setDraft((current) => [current.trim(), text].filter(Boolean).join(" ").slice(0, 600))} />
                    <p role="status" className="dialog-notice">{notice}</p>
                    <p className="muted small">{t.local}</p>
                </div>
                <div className="dialog-side">
                    <div className="face-frame">
                        <RobotFace expression={expression} color={look.color} style={look.style} motion={look.motion && active}
                            readSpeech={active ? dialog.readSpeech : undefined} label={`${text.face}: ${text[expression]}`} />
                    </div>
                    <p className="hub-face-name"><strong>{text[expression]}</strong></p>
                    <RobotFaces t={hub} device={device} allowed={active} />
                    <div className="dialog-options">
                        <label>{t.language}
                            <select value={settings.mode} disabled={dialog.pending} onChange={(event) => {
                                const mode = event.target.value;
                                if (isMode(mode)) setSettings((old) => ({ ...old, mode }));
                            }}>
                                <option value="auto">{t.auto}</option>
                                <option value="ukrainian">Українська</option>
                                <option value="polish">Polski</option>
                                <option value="english">English</option>
                            </select>
                        </label>
                        <label>{t.tutor}
                            <select value={settings.tutorLocale ?? ""} disabled={dialog.pending} onChange={(event) => {
                                const locale = event.target.value;
                                setSettings((old) => ({ ...old, tutorLocale: isLocale(locale) ? locale : null }));
                            }}>
                                <option value="">{t.none}</option>
                                <option value="uk-UA">Українська</option>
                                <option value="pl-PL">Polski</option>
                                <option value="en-US">English</option>
                            </select>
                        </label>
                    </div>
                    <label className="toggle">
                        <input type="checkbox" checked={settings.allowHumor} disabled={dialog.pending} onChange={(event) => setSettings((old) => ({ ...old, allowHumor: event.target.checked }))} />
                        {t.humor}
                    </label>
                    <label className="toggle">
                        <input type="checkbox" checked={settings.useContext ?? false} disabled={dialog.pending}
                            onChange={(event) => setSettings((old) => ({ ...old, useContext: event.target.checked }))} />
                        {t.useContext}
                    </label>
                    <p className="muted small">{t.locale}: {dialog.lastReliableLocale ?? "—"}</p>
                    <VoicePanel
                        dialog={dialog}
                        t={t}
                        allowed={allowed}
                    />
                </div>
            </div>
        </section>
    );
}
