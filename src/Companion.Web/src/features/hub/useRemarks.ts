import { useEffect, useRef } from "react";
import type { DeviceStatus } from "../../contracts/physicalDevice";
import type { Locale } from "../../localization/messages";
import { PiperVoice } from "../dialog/piperVoice";
import { Grumbler, writeRemark } from "./remarks";

// busy: another voice or a check goes first. Silence, Stop and the switch of the conversation faces end it.
export function useRemarks(on: boolean, busy: boolean, status: DeviceStatus | null, locale: Locale, onVoice: (speaking: boolean) => void) {
    const player = useRef<PiperVoice | null>(null);
    const grumbler = useRef(new Grumbler());
    useEffect(() => {
        const voice = new PiperVoice(() => undefined, { start: () => onVoice(true), end: () => onVoice(false) });
        player.current = voice;
        return () => { voice.stop(); player.current = null; };
    }, [onVoice]);
    const writing = useRef(false);
    const pausedUntil = useRef(0);
    const allowed = on && !busy && status !== null && status.connected && status.armed && !status.muted && status.dialogExpressions;
    // The Ukrainian voice needs some 10 s to wake up, so the first petting already does it.
    const soon = allowed && locale === "uk-UA" && status.robot !== null && status.robot.pets > 0;
    useEffect(() => {
        if (!soon) return;
        const waking = new AbortController();
        void fetch("/api/voice/uk-UA/prepare", { method: "POST", cache: "no-store", signal: waking.signal }).catch(() => undefined);
        return () => waking.abort();
    }, [soon]);
    useEffect(() => {
        if (!allowed) player.current?.stop();
        if (!status) return; // not known at this moment
        const line = grumbler.current.follow(status.robot, allowed, locale, performance.now());
        if (line) player.current?.play(line, locale);
        const wanted = allowed && status.robot && !writing.current && performance.now() >= pausedUntil.current
            ? grumbler.current.wants(status.robot, locale) : null;
        if (!wanted) return;
        writing.current = true;
        writeRemark(locale, wanted.feeling, wanted.said, AbortSignal.timeout(15000))
            .then((text) => { if (text) grumbler.current.keep(wanted.feeling, locale, text); else pausedUntil.current = performance.now() + 15000; })
            .catch(() => { pausedUntil.current = performance.now() + 15000; })
            .finally(() => { writing.current = false; });
    }, [allowed, status, locale]);
    return () => player.current?.stop();
}
