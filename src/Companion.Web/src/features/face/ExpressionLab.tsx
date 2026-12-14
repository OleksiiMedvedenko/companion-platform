import { useEffect, useRef, useState } from "react";
import type { Messages } from "../../localization/messages";
import type { Expression, FaceStyle } from "./faceModel";
import { defaultColor, expressions, isColor, palette } from "./faceModel";
import { RobotFace } from "./RobotFace";

export function ExpressionLab({ t }: { t: Messages }) {
    const [expression, setExpression] = useState<Expression>("neutral");
    const [style, setStyle] = useState<FaceStyle>("soft");
    const [color, setColor] = useState(defaultColor);
    const [motion, setMotion] = useState(true);
    const [petting, setPetting] = useState(false);
    const [reactionId, setReactionId] = useState(0);
    const timer = useRef<number | undefined>(undefined);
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
        clearPetting();
        setExpression("neutral");
        setStyle("soft");
        setColor(defaultColor);
        setMotion(true);
    };
    const visibleExpression = petting ? "affection" : expression;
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
                    <button
                        className="face-frame"
                        onClick={pet}
                        aria-label={t.touch}
                    >
                        <RobotFace
                            expression={visibleExpression}
                            color={color}
                            style={style}
                            motion={motion}
                            reactionId={reactionId}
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
                </div>
                <div className="controls">
                    <fieldset>
                        <legend>{t.expression}</legend>
                        <div className="choice-grid">
                            {expressions.map((item) => (
                                <button
                                    key={item}
                                    aria-pressed={
                                        expression === item && !petting
                                    }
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
                            <button
                                aria-pressed={style === "soft"}
                                onClick={() => setStyle("soft")}
                            >
                                {t.soft}
                            </button>
                            <button
                                aria-pressed={style === "pixel"}
                                onClick={() => setStyle("pixel")}
                            >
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
                                    if (isColor(event.target.value))
                                        setColor(event.target.value);
                                }}
                            />
                            <code>{color.toUpperCase()}</code>
                        </div>
                    </fieldset>
                    <label className="toggle">
                        <input
                            type="checkbox"
                            checked={motion}
                            onChange={(event) =>
                                setMotion(event.target.checked)
                            }
                        />
                        {t.motion}
                    </label>
                    <p className="muted small">{t.motionHint}</p>
                    <button className="reset" onClick={reset}>
                        {t.reset}
                    </button>
                </div>
            </div>
        </section>
    );
}
