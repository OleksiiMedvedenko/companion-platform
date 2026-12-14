import { useCallback, useEffect, useRef, useState } from "react";
import { advanceArticulation, articulationFrame, initialArticulation, silentSpeech } from "./speechModel";
import type { Articulation, SpeechFrame } from "./speechModel";

const samples = {
    "en-US": new URL("../../assets/speech/en-US.wav", import.meta.url).href,
    "pl-PL": new URL("../../assets/speech/pl-PL.wav", import.meta.url).href,
};

export type SampleLanguage = keyof typeof samples;

type Session = {
    context: AudioContext;
    controller: AbortController;
    source?: AudioBufferSourceNode;
    analyser?: AnalyserNode;
    waveform: Float32Array<ArrayBuffer>;
    articulation: Articulation;
    lastAt: number;
};

type PreviewStatus = "idle" | "loading" | "playing" | "error";

function dispose(session: Session): void {
    session.controller.abort();
    if (session.source) {
        session.source.onended = null;
        try { session.source.stop(); } catch { /* The source may not have started. */ }
        session.source.disconnect();
    }
    session.analyser?.disconnect();
    if (session.context.state !== "closed") void session.context.close().catch(() => undefined);
}

export function useSpeechPreview() {
    const active = useRef<Session | null>(null);
    const [status, setStatus] = useState<PreviewStatus>("idle");
    const release = useCallback(() => {
        const session = active.current;
        active.current = null;
        if (session) dispose(session);
    }, []);
    const stop = useCallback(() => {
        release();
        setStatus("idle");
    }, [release]);
    useEffect(() => {
        const onVisibilityChange = () => { if (document.hidden) stop(); };
        document.addEventListener("visibilitychange", onVisibilityChange);
        return () => {
            document.removeEventListener("visibilitychange", onVisibilityChange);
            release();
        };
    }, [release, stop]);

    const play = useCallback(async (locale: SampleLanguage) => {
        release();
        let session: Session | undefined;
        try {
            const context = new AudioContext();
            session = { context, controller: new AbortController(), waveform: new Float32Array(512), articulation: initialArticulation(), lastAt: 0 };
            active.current = session;
            setStatus("loading");
            await context.resume();
            const response = await fetch(samples[locale], { signal: session.controller.signal });
            if (!response.ok) throw new Error("Sample unavailable");
            const buffer = await context.decodeAudioData(await response.arrayBuffer());
            if (active.current !== session) return;
            const source = context.createBufferSource();
            const analyser = context.createAnalyser();
            analyser.fftSize = session.waveform.length;
            source.buffer = buffer;
            source.connect(analyser);
            const gain = context.createGain();
            gain.gain.value = 0.55;
            analyser.connect(gain).connect(context.destination);
            session.source = source;
            session.analyser = analyser;
            source.onended = () => { if (active.current === session) stop(); };
            source.start();
            setStatus("playing");
        } catch {
            if (!session || active.current === session) {
                release();
                setStatus("error");
            }
        }
    }, [release, stop]);

    const readSpeech = useCallback((now: number): SpeechFrame => {
        const session = active.current;
        if (!session?.analyser || session.context.state !== "running") return silentSpeech;
        session.analyser.getFloatTimeDomainData(session.waveform);
        const elapsed = session.lastAt ? Math.min(100, now - session.lastAt) : 16;
        session.articulation = advanceArticulation(session.articulation, session.waveform, elapsed);
        session.lastAt = now;
        return articulationFrame(session.articulation);
    }, []);
    return { status, play, stop, readSpeech };
}
