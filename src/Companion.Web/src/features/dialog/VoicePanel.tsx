import type { DialogMessages } from "../../localization/dialogMessages";
import type { Locale } from "../../localization/messages";
import type { useDialog } from "./useDialog";
import { isVoiceLocale, voiceSamples } from "./piperVoice";

type Props = {
    dialog: ReturnType<typeof useDialog>;
    t: DialogMessages;
    allowed: boolean;
    locale: Locale;
};

export function VoicePanel({ dialog, t, allowed, locale }: Props) {
    const { choice, voices, status } = dialog;
    const sampleLocale = isVoiceLocale(choice.uri) ? choice.uri : locale;
    return (
        <fieldset className="dialog-voice">
            <legend>{t.pcVoice}</legend>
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
                        {voice.engine ?? "Piper"} · {voice.name} · {voice.locale}
                    </option>)}
                </select>
                <button type="button" disabled={!voices.some((voice) => voice.locale === sampleLocale) || !allowed || dialog.pending}
                    onClick={() => dialog.audition(sampleLocale, voiceSamples[sampleLocale])}>
                    {t.audition}
                </button>
                <button type="button" disabled={status !== "speaking"} onClick={dialog.stop}>{t.stopVoice}</button>
            </div>
            <small role="status">
                {!voices.length || status === "unavailable" ? t.noVoice :
                    status === "failed" ? t.voiceFailed : status === "speaking" ? t.speaking : t.voiceHint}
            </small>
        </fieldset>
    );
}
