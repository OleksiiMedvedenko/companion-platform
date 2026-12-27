import { useEffect, useRef, useState } from "react";
import type { Messages } from "../../localization/messages";
import type { Expression, FaceStyle } from "./faceModel";
import { defaultColor, expressions, isColor, palette } from "./faceModel";
import { drowsyModes } from "./drowsyModel";
import type { DrowsyMode } from "./drowsyModel";
import { RobotFace } from "./RobotFace";
import { useSpeechPreview } from "./useSpeechPreview";
import type { SampleLanguage } from "./useSpeechPreview";

export function ExpressionLab({ t }: { t: Messages }) {
    const [expression, setExpression] = useState<Expression | DrowsyMode>("neutral");
    const [style, setStyle] = useState<FaceStyle>("pixel");
    const [color, setColor] = useState(defaultColor);
    const [motion, setMotion] = useState(true);
    const [petting, setPetting] = useState(false);
    const [reactionId, setReactionId] = useState(0);
    const [sampleLanguage, setSampleLanguage] = useState<SampleLanguage>("en-US");
    const timer = useRef<number | undefined>(undefined);
    const speech = useSpeechPreview();
    const busy = speech.status === "loading" || speech.status === "playing";

    useEffect(() => () => window.clearTimeout(timer.current), []);
    const clearPetting = () => {
        window.clearTimeout(timer.current);
        setPetting(false);
    };
    const pet = () => {
        window.clearTimeout(timer.current);
        setPetting(true);
        setReactionId((id) => id + 1);
        timer.current = window.setTimeout(() => setPetting(false), 3200);
    };
    const reset = () => {
        speech.stop();
        clearPetting();
        setExpression("neutral");
        setStyle("pixel");
        setColor(defaultColor);
        setMotion(true);
        setSampleLanguage("en-US");
    };
    const visibleExpression = petting ? "affection" : expression;
    const drowsy = drowsyModes.find((mode) => mode === visibleExpression);
    const drawn = visibleExpression === "drowsy" || visibleExpression === "peek" ? "neutral" : visibleExpression;

    return (
        <section className="panel lab" aria-labelledby="lab-title">
            <div className="section-heading">
                <div>
                    <p className="eyebrow">01 / {t.lab}</p>
                    <h2 id="lab-title">{t.face}</h2>
                    <p className="muted">{t.labHint}</p>
                </div>
                <span className="tag">320 × 240</span>
            </div>
            <div className="lab-grid">
                <div className="face-column">
                    <button className="face-frame" onClick={pet} aria-label={t.touch}>
                        <RobotFace
                            expression={drawn}
                            drowsy={drowsy}
                            color={color}
                            style={style}
                            motion={motion}
                            reactionId={reactionId}
                            readSpeech={speech.readSpeech}
                            label={`${t.face}: ${t[visibleExpression]}`}
                        />
                    </button>
                    <div className="face-footer">
                        <span className="expression-status" aria-live="polite">
                            <span className="indicator" />
                            {t[visibleExpression]}
                        </span>
                        <button className="primary" onClick={pet}>
                            {t.touch} <span aria-hidden="true">♡</span>
                        </button>
                    </div>
                    <p className="muted small">{t.touchHint}</p>
                    <fieldset className="speech-preview">
                        <legend>{t.speechPreview}</legend>
                        <label className="sample-language">
                            {t.sampleLanguage}
                            <select
                                value={sampleLanguage}
                                disabled={busy}
                                onChange={(event) => {
                                    const value = event.target.value;
                                    if (value === "en-US" || value === "pl-PL" || value === "uk-UA") setSampleLanguage(value);
                                }}
                            >
                                <option value="en-US">English</option>
                                <option value="pl-PL">Polski</option>
                                <option value="uk-UA">Українська</option>
                            </select>
                        </label>
                        <div className="segmented">
                            <button disabled={busy} onClick={() => void speech.play(sampleLanguage)}>
                                {t.playSample}
                            </button>
                            <button disabled={!busy} onClick={speech.stop}>
                                {t.stopSample}
                            </button>
                        </div>
                        <p role="status" className="muted small">
                            {speech.status === "loading" ? t.speechLoading : speech.status === "playing" ? t.speechPlaying : speech.status === "error" ? t.speechError : t.speechHint}
                        </p>
                    </fieldset>
                </div>
                <div className="controls">
                    <fieldset>
                        <legend>{t.expression}</legend>
                        <div className="choice-grid">
                            {[...expressions, ...drowsyModes].map((item) => (
                                <button
                                    key={item}
                                    aria-pressed={expression === item && !petting}
                                    onClick={() => {
                                        clearPetting();
                                        setExpression(item);
                                    }}
                                >
                                    {t[item]}
                                </button>
                            ))}
                        </div>
                    </fieldset>
                    <fieldset>
                        <legend>{t.style}</legend>
                        <div className="segmented">
                            <button aria-pressed={style === "soft"} onClick={() => setStyle("soft")}>
                                {t.soft}
                            </button>
                            <button aria-pressed={style === "pixel"} onClick={() => setStyle("pixel")}>
                                {t.pixel}
                            </button>
                        </div>
                    </fieldset>
                    <fieldset>
                        <legend>{t.color}</legend>
                        <div className="swatches">
                            {palette.map((item) => (
                                <button
                                    key={item}
                                    className="swatch"
                                    style={{ backgroundColor: item }}
                                    aria-label={`${t.color}: ${item}`}
                                    aria-pressed={color.toUpperCase() === item}
                                    onClick={() => setColor(item)}
                                />
                            ))}
                            <input
                                type="color"
                                aria-label={t.color}
                                value={color}
                                onChange={(event) => {
                                    if (isColor(event.target.value)) setColor(event.target.value);
                                }}
                            />
                            <code>{color.toUpperCase()}</code>
                        </div>
                    </fieldset>
                    <label className="toggle">
                        <input type="checkbox" checked={motion} onChange={(event) => setMotion(event.target.checked)} />
                        {t.motion}
                    </label>
                    <p className="muted small">{t.motionHint}</p>
                    <button className="reset" onClick={reset}>{t.reset}</button>
                </div>
            </div>
        </section>
    );
}
