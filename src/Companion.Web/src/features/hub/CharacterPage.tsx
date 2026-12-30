import type { DialogMessages } from "../../localization/dialogMessages";
import type { HubMessages } from "../../localization/hubMessages";
import type { Locale, messages } from "../../localization/messages";
import { MemoryPanel } from "../dialog/MemoryPanel";
import { memoryMessages } from "../../localization/memoryMessages";
import { PersonalityPanel } from "../dialog/PersonalityPanel";
import { isColor, palette } from "../face/faceModel";
import { RobotFace } from "../face/RobotFace";
import { defaultLook } from "./look";
import type { Look } from "./look";
import { ThemePicker } from "./ThemePicker";

type Props = {
    t: HubMessages; text: (typeof messages)["en-US"]; dialog: DialogMessages; online: boolean; locale: Locale;
    look: Look; change: (look: Look) => void;
    remarks: boolean; setRemarks: (on: boolean) => void;
};

export function CharacterPage({ t, text, dialog, online, locale, look, change, remarks, setRemarks }: Props) {
    return (
        <div className="hub-columns">
            <div className="hub-column">
                <section className="panel" aria-labelledby="look-title">
                    <h2 id="look-title">{t.lookTitle}</h2>
                    <div className="face-frame">
                        <RobotFace expression="neutral" color={look.color} style={look.style} motion={look.motion} label={`${text.face}: ${text.neutral}`} />
                    </div>
                    <div className="controls">
                        <fieldset>
                            <legend>{text.style}</legend>
                            <div className="segmented">
                                <button aria-pressed={look.style === "soft"} onClick={() => change({ ...look, style: "soft" })}>{text.soft}</button>
                                <button aria-pressed={look.style === "pixel"} onClick={() => change({ ...look, style: "pixel" })}>{text.pixel}</button>
                            </div>
                        </fieldset>
                        <fieldset>
                            <legend>{text.color}</legend>
                            <div className="swatches">
                                {palette.map((item) => (
                                    <button key={item} className="swatch" style={{ backgroundColor: item }} aria-label={`${text.color}: ${item}`}
                                        aria-pressed={look.color.toUpperCase() === item} onClick={() => change({ ...look, color: item })} />
                                ))}
                                <input type="color" aria-label={text.color} value={look.color}
                                    onChange={(event) => { if (isColor(event.target.value)) change({ ...look, color: event.target.value }); }} />
                                <code>{look.color.toUpperCase()}</code>
                            </div>
                        </fieldset>
                        <label className="toggle">
                            <input type="checkbox" checked={look.motion} onChange={(event) => change({ ...look, motion: event.target.checked })} />
                            {text.motion}
                        </label>
                        <p className="muted small">{text.motionHint}</p>
                        <button className="reset" onClick={() => change(defaultLook)}>{t.resetLook}</button>
                        <p className="muted small">{t.lookNote}</p>
                    </div>
                </section>
            </div>
            <div className="hub-column">
                <ThemePicker t={t} />
                <MemoryPanel key={online ? "memory-online" : "memory-offline"} t={memoryMessages[locale]} online={online} locale={locale} />
                <PersonalityPanel key={online ? "online" : "offline"} t={dialog} online={online} />
                <section className="panel" aria-labelledby="remarks-title">
                    <h2 id="remarks-title">{t.remarksTitle}</h2>
                    <label className="toggle">
                        <input type="checkbox" checked={remarks} onChange={(event) => setRemarks(event.target.checked)} />
                        {t.remarksOn}
                    </label>
                    <p className="muted small">{t.remarksHint}</p>
                </section>
                <section className="panel" aria-labelledby="light-title">
                    <h2 id="light-title">{t.lightTitle}</h2>
                    <p className="muted">{t.lightNote} <span className="tag planned">{t.plannedTitle}</span></p>
                </section>
            </div>
        </div>
    );
}
