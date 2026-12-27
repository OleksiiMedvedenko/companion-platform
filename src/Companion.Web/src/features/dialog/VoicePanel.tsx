import type { DialogMessages } from "../../localization/dialogMessages";
import type { Locale } from "../../localization/messages";
import type { useDialog } from "./useDialog";
import { voiceSamples } from "./piperVoice";

const locales: readonly Locale[] = ["uk-UA", "pl-PL", "en-US"];

type Props = {
    dialog: ReturnType<typeof useDialog>;
    t: DialogMessages;
    allowed: boolean;
};

export function VoicePanel({ dialog, t, allowed }: Props) {
    const { choice, voices, status } = dialog;
    return (
        <fieldset className="dialog-voice">
            <legend>{t.pcVoice}</legend>
            <ul className="voice-list">
                {locales.map((item) => {
                    const voice = voices.find((entry) => entry.locale === item);
                    return (
                        <li key={item} data-voice={item}>
                            <span>{t.voiceLanguage[item]}</span>
                            <strong>{voice ? `${voice.name} · ${voice.engine ?? "Piper"}` : t.voiceOff}</strong>
                            <button type="button" aria-label={`${t.audition}: ${t.voiceLanguage[item]}`} disabled={!voice || !allowed || dialog.pending}
                                onClick={() => dialog.audition(item, voiceSamples[item](dialog.name))}>{t.audition}</button>
                        </li>
                    );
                })}
            </ul>
            <label className="toggle">
                <input type="checkbox" disabled={!choice.enabled && (!voices.length || !allowed || dialog.pending)}
                    checked={choice.enabled}
                    onChange={(event) => dialog.choose({ ...choice, enabled: event.target.checked })} />
                {t.readNew}
            </label>
            <div className="dialog-actions">
                <select aria-label={t.pcVoice} value={choice.uri} disabled={!voices.length || dialog.pending}
                    onChange={(event) => dialog.choose({ ...choice, uri: event.target.value })}>
                    <option value="">{t.byLanguage}</option>
                    {voices.map((voice) => <option key={voice.locale} value={voice.locale}>
                        {t.voiceLanguage[voice.locale]} · {voice.name}
                    </option>)}
                </select>
                <button type="button" disabled={status !== "speaking"} onClick={dialog.stop}>{t.stopVoice}</button>
            </div>
            <small role="status">
                {!voices.length || status === "unavailable" ? t.noVoice :
                    status === "failed" ? t.voiceFailed : status === "speaking" ? t.speaking : t.voiceHint}
            </small>
        </fieldset>
    );
}
