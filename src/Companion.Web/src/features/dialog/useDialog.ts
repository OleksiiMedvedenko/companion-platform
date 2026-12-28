import { useCallback, useEffect, useRef, useState } from "react";
import { getPetState } from "../../services/companionApi";
import { sendDialog } from "../../services/dialogApi";
import type { DialogSettings } from "../../contracts/dialog";
import type { Locale } from "../../localization/messages";
import { DialogSession, initialDialog } from "./dialogSession";
import { getSpeaker, PiperVoice, silent } from "./piperVoice";
import type { PiperVoiceInfo, VoiceChoice, VoiceStatus } from "./piperVoice";
import { VoiceMotion } from "../face/voiceMotion";

export function useDialog(generation: number | null, onVoice: (speaking: boolean) => void) {
    const [snapshot, setSnapshot] = useState(initialDialog);
    const [name, setName] = useState("Companion");
    const [voices, setVoices] = useState<PiperVoiceInfo[]>([]);
    const [choice, setChoice] = useState(silent);
    const [status, setStatus] = useState<VoiceStatus>("idle");
    const [emotion, setEmotion] = useState<"neutral" | "happy" | null>(null);
    const [preview, setPreview] = useState<"neutral" | "happy" | null>(null);
    const previewTimer = useRef<number | undefined>(undefined);
    const player = useRef<PiperVoice | null>(null);
    const session = useRef<DialogSession | null>(null);
    const epoch = useRef(0);
    const mouth = useRef(new VoiceMotion());
    const readSpeech = useCallback((now: number) => mouth.current.sample(now), []);

    function stop() {
        epoch.current++;
        player.current?.stop();
        mouth.current.reset();
        window.clearTimeout(previewTimer.current);
        setEmotion(null);
        setPreview(null);
        setStatus("idle");
    }

    useEffect(() => {
        const voiceMotion = mouth.current;
        const discovery = new AbortController();
        void getSpeaker(discovery.signal).then((speaker) => {
            if (discovery.signal.aborted) return;
            setName(speaker.name);
            setVoices(speaker.voices);
        });
        player.current = new PiperVoice(setStatus, {
            start: (text) => { voiceMotion.start(text, performance.now()); onVoice(true); },
            end: () => { voiceMotion.end(); onVoice(false); },
        });
        const current = new DialogSession({ send: sendDialog, read: getPetState }, setSnapshot);
        session.current = current;
        return () => {
            discovery.abort();
            current.dispose();
            session.current = null;
            player.current?.stop();
            player.current = null;
            voiceMotion.reset();
            window.clearTimeout(previewTimer.current);
        };
    }, [onVoice]);

    const warmHolos = choice.enabled && (!choice.uri || choice.uri === "uk-UA") &&
        voices.some((voice) => voice.locale === "uk-UA" && voice.engine === "HolosTTS");
    useEffect(() => {
        if (!warmHolos || generation === null || document.hidden) return;
        const controller = new AbortController();
        // Warm the model without sending text or playing sound. Normal synthesis can still start it.
        void fetch("/api/voice/uk-UA/prepare", {
            method: "POST", cache: "no-store", signal: controller.signal,
        }).catch(() => undefined);
        return () => controller.abort();
    }, [warmHolos, generation]);

    function play(text: string, locale: Locale) {
        if (!voices.some((voice) => voice.locale === locale) || (choice.uri && choice.uri !== locale)) {
            setStatus("unavailable");
            return;
        }
        player.current?.play(text, locale);
    }

    useEffect(() => {
        const current = session.current;
        const sync = () => {
            if (document.hidden || generation === null) stop();
            current?.setPermission(document.hidden ? null : generation);
        };
        sync();
        document.addEventListener("visibilitychange", sync);
        return () => {
            stop();
            current?.setPermission(null);
            document.removeEventListener("visibilitychange", sync);
        };
    }, [generation]);

    return {
        ...snapshot,
        name, voices, choice, status, stop, readSpeech,
        expression: status === "speaking" ? emotion : preview,
        choose: (value: VoiceChoice) => {
            stop();
            setChoice(value);
        },
        audition: (locale: Locale, text: string) => {
            if (generation === null || document.hidden || snapshot.pending) return;
            stop();
            if (voices.some((voice) => voice.locale === locale)) player.current?.play(text, locale);
        },
        send: (text: string, settings: DialogSettings) => {
            stop();
            const token = epoch.current;
            return session.current?.send(text, settings, (result) => {
                if (token !== epoch.current || document.hidden) return;
                if (result.outcome === "completed") {
                    setEmotion(result.emotion);
                    setPreview(result.emotion);
                    window.clearTimeout(previewTimer.current);
                    previewTimer.current = window.setTimeout(() => setPreview(null), 3500);
                    if (choice.enabled && result.privacyMode === "guest" && result.text)
                        play(result.text, result.language.locale);
                }
            });
        },
        cancel: () => { stop(); session.current?.cancel(); },
        clear: () => { stop(); session.current?.clear(); setChoice(silent); },
    };
}
