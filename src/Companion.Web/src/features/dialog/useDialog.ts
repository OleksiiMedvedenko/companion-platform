import { useEffect, useRef, useState } from "react";
import { getPetState } from "../../services/companionApi";
import { sendDialog } from "../../services/dialogApi";
import type { DialogSettings } from "../../contracts/dialog";
import type { Locale } from "../../localization/messages";
import { DialogSession, initialDialog } from "./dialogSession";
import { LocalVoice, localVoices, silent } from "./localVoice";
import type { VoiceChoice, VoiceStatus } from "./localVoice";

export function useDialog(generation: number | null) {
    const [snapshot, setSnapshot] = useState(initialDialog);
    const [voices, setVoices] = useState<SpeechSynthesisVoice[]>([]);
    const [choice, setChoice] = useState(silent);
    const [status, setStatus] = useState<VoiceStatus>("idle");
    const player = useRef<LocalVoice | null>(null);
    const session = useRef<DialogSession | null>(null);
    const epoch = useRef(0);

    function stop() {
        epoch.current++;
        player.current?.stop();
        setStatus("idle");
    }

    useEffect(() => {
        const current = new DialogSession({ send: sendDialog, read: getPetState }, setSnapshot);
        session.current = current;
        const synth = window.speechSynthesis;
        const refresh = () => setVoices(localVoices(synth.getVoices()));
        if (synth && typeof SpeechSynthesisUtterance !== "undefined") {
            player.current = new LocalVoice(synth, (text) => new SpeechSynthesisUtterance(text), setStatus);
            refresh();
            synth.addEventListener("voiceschanged", refresh);
        }
        return () => {
            synth?.removeEventListener("voiceschanged", refresh);
            current.dispose();
            session.current = null;
            player.current?.stop();
            player.current = null;
        };
    }, []);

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
        voices, choice, status, stop,
        choose: (value: VoiceChoice) => {
            stop();
            setChoice(value);
        },
        audition: (locale: Locale, text: string) => {
            if (generation === null || document.hidden || snapshot.pending) return;
            stop();
            player.current?.play(text, locale, choice.uri);
        },
        send: (text: string, settings: DialogSettings) => {
            stop();
            const token = epoch.current;
            return session.current?.send(text, settings, (result) => {
                if (token === epoch.current && !document.hidden) player.current?.reply(result, choice);
            });
        },
        cancel: () => { stop(); session.current?.cancel(); },
        clear: () => { stop(); session.current?.clear(); setChoice(silent); },
    };
}
