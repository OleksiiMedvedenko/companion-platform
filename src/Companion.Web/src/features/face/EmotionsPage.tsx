import { useEffect, useRef, useState } from "react";
import { maySubmit } from "../../contracts/physicalDevice";
import type { HubMessages } from "../../localization/hubMessages";
import { messages } from "../../localization/messages";
import type { Locale } from "../../localization/messages";
import { physicalMessages } from "../../localization/physicalMessages";
import type { usePhysicalDevice } from "../device/usePhysicalDevice";
import type { Look } from "../hub/look";
import type { Page } from "../hub/pages";
import { emotions, isSendable, planned } from "./emotionCatalog";
import type { Emotion } from "./emotionCatalog";
import { FaceThumb } from "./FaceThumb";
import { RobotFace } from "./RobotFace";
import { useSpeechPreview } from "./useSpeechPreview";
import type { SampleLanguage } from "./useSpeechPreview";

type Props = { t: HubMessages; locale: Locale; look: Look; device: ReturnType<typeof usePhysicalDevice>; open: (page: Page) => void };

export function EmotionsPage({ t, locale, look, device, open }: Props) {
    const text = messages[locale], physical = physicalMessages[locale];
    const [emotion, setEmotion] = useState<Emotion>("neutral");
    const [toRobot, setToRobot] = useState(false);
    const [petting, setPetting] = useState(false);
    const [reactionId, setReactionId] = useState(0);
    const [sampleLanguage, setSampleLanguage] = useState<SampleLanguage>(locale);
    const timer = useRef<number | undefined>(undefined);
    const speech = useSpeechPreview();
    const busy = speech.status === "loading" || speech.status === "playing";
    const { status, pending, receipt } = device;
    const last = status?.connected ? status.lastExpression : null;

    useEffect(() => () => window.clearTimeout(timer.current), []);
    const pet = () => {
        window.clearTimeout(timer.current);
        setPetting(true);
        setReactionId((id) => id + 1);
        timer.current = window.setTimeout(() => setPetting(false), 3200);
    };
    const ready = (item: Emotion) => !toRobot || (isSendable(item) && maySubmit(status, pending, `expression/${item}`));
    const choose = (item: Emotion) => {
        if (!ready(item)) return;
        window.clearTimeout(timer.current);
        setPetting(false);
        setEmotion(item);
        if (toRobot && isSendable(item)) void device.submit(`expression/${item}`);
    };
    const shown = petting ? "affection" : emotion;
    const group = (id: "self" | "button") => (
        <section className="panel" aria-labelledby={`emotions-${id}`}>
            <h2 id={`emotions-${id}`}>{t[id]} <span className="tag">{emotions[id].length}</span></h2>
            <div className="emotion-grid">
                {emotions[id].map((item) => (
                    <button key={item} className="emotion" data-emotion={item} aria-label={text[item]} aria-pressed={emotion === item && !petting}
                        disabled={!ready(item)} onClick={() => choose(item)}>
                        <FaceThumb emotion={item} color={look.color} style={look.style} />
                        <strong>{text[item]}</strong>
                        <span>{toRobot && !isSendable(item) ? t.ownOnly : t.when[item]}</span>
                    </button>
                ))}
            </div>
        </section>
    );
    return (
        <div className="hub-columns emotions">
            <div className="hub-column">
                <section className="panel" aria-labelledby="emotion-face">
                    <h2 id="emotion-face">{text.face}</h2>
                    <button className="face-frame" onClick={pet} aria-label={text.touch}>
                        <RobotFace expression={isSendable(shown) ? shown : "neutral"} drowsy={isSendable(shown) ? undefined : shown}
                            color={look.color} style={look.style} motion={look.motion} reactionId={reactionId}
                            readSpeech={speech.readSpeech} label={`${text.face}: ${text[shown]}`} />
                    </button>
                    <p className="hub-face-name" aria-live="polite"><strong>{text[shown]}</strong></p>
                    <p className="muted small">{text.touchHint}</p>
                    <button className="reset" onClick={() => open("character")}>{t.lookLink}</button>
                    <fieldset className="emotion-target">
                        <legend>{t.target}</legend>
                        <div className="segmented">
                            <button aria-pressed={!toRobot} onClick={() => setToRobot(false)}>{t.onPc}</button>
                            <button aria-pressed={toRobot} onClick={() => setToRobot(true)}>{t.onRobot}</button>
                        </div>
                    </fieldset>
                    <p role="status" className="small">
                        {!toRobot ? null : !status?.connected || !status.armed ? t.robotNotReady
                            : !status.expressionsSupported ? physical.expressionUnavailable
                            : last ? `${physical.lastExpression}: ${text[last.pose]} · ${physical[last.result]}`
                            : pending ? physical.pending : receipt ? physical[receipt.result] : null}
                    </p>
                    <fieldset className="speech-preview">
                        <legend>{text.speechPreview}</legend>
                        <label className="sample-language">
                            {text.sampleLanguage}
                            <select value={sampleLanguage} disabled={busy} onChange={(event) => {
                                const value = event.target.value;
                                if (value === "en-US" || value === "pl-PL" || value === "uk-UA") setSampleLanguage(value);
                            }}>
                                <option value="en-US">English</option>
                                <option value="pl-PL">Polski</option>
                                <option value="uk-UA">Українська</option>
                            </select>
                        </label>
                        <div className="segmented">
                            <button disabled={busy} onClick={() => void speech.play(sampleLanguage)}>{text.playSample}</button>
                            <button disabled={!busy} onClick={speech.stop}>{text.stopSample}</button>
                        </div>
                        <p role="status" className="muted small">
                            {speech.status === "loading" ? text.speechLoading : speech.status === "playing" ? text.speechPlaying : speech.status === "error" ? text.speechError : text.speechHint}
                        </p>
                    </fieldset>
                </section>
            </div>
            <div className="hub-column">
                {group("self")}
                {group("button")}
                <section className="panel" aria-labelledby="emotions-planned">
                    <h2 id="emotions-planned">{t.plannedTitle} <span className="tag">{planned.length}</span></h2>
                    <ul className="planned-list">
                        {planned.map((id) => <li key={id}><strong>{t.planned[id].title}</strong><span>{t.planned[id].about}</span></li>)}
                    </ul>
                </section>
            </div>
        </div>
    );
}
