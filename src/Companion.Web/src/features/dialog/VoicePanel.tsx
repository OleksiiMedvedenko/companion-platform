import type { DialogMessages } from "../../localization/dialogMessages";
import type { Locale } from "../../localization/messages";
import type { useDialog } from "./useDialog";

const samples = {
    "uk-UA": "Привіт! Я КоКо. Я не сплю, я просто дуже повільно моргаю.",
    "pl-PL": "Cześć! Tu KoKo. Nie śpię, tylko bardzo wolno mrugam.",
    "en-US": "Hi! I’m KoKo. I’m awake. That was just a very slow blink.",
};

type Props = {
    dialog: ReturnType<typeof useDialog>;
    t: DialogMessages;
    allowed: boolean;
    locale: Locale;
};

export function VoicePanel({ dialog, t, allowed, locale }: Props) {
    const { choice, voices, status } = dialog;
    const selected = voices.find((voice) => voice.voiceURI === choice.uri);
    const language = selected?.lang.toLowerCase() ?? locale.toLowerCase();
    const sample = (Object.keys(samples) as Locale[]).find((key) => key.toLowerCase() === language);
    return (
        <fieldset className="dialog-voice">
            <legend>{t.pcVoice}</legend>
            <label className="toggle">
                <input
                    type="checkbox"
                    disabled={!choice.enabled && (!voices.length || !allowed || dialog.pending)}
                    checked={choice.enabled}
                    onChange={(event) => dialog.choose({ ...choice, enabled: event.target.checked })}
                />
                {t.readNew}
            </label>
            <div className="dialog-actions">
                <select
                    aria-label={t.pcVoice}
                    value={choice.uri}
                    disabled={!voices.length || dialog.pending}
                    onChange={(event) => dialog.choose({ ...choice, uri: event.target.value })}
                >
                    <option value="">{t.byLanguage}</option>
                    {choice.uri && !selected && <option value={choice.uri}>{t.noVoice}</option>}
                    {voices.map((voice) => (
                        <option key={voice.voiceURI} value={voice.voiceURI}>
                            {voice.lang} · {voice.name}
                        </option>
                    ))}
                </select>
                <button
                    type="button"
                    disabled={!voices.length || !allowed || dialog.pending || !sample}
                    onClick={() => sample && dialog.audition(sample, samples[sample])}
                >
                    {t.audition}
                </button>
                <button type="button" disabled={status !== "speaking"} onClick={dialog.stop}>
                    {t.stopVoice}
                </button>
            </div>
            <small role="status">
                {!voices.length || status === "unavailable" ? t.noVoice :
                    status === "failed" ? t.voiceFailed : status === "speaking" ? t.speaking : t.voiceHint}
            </small>
        </fieldset>
    );
}
