import { useCallback, useEffect, useRef, useState } from "react";
import type { DialogMessages } from "../../localization/dialogMessages";
import { encodePcmWav } from "./pcmWav";

type Language = "auto" | "uk" | "pl" | "en";
type Session = {
    controller: AbortController;
    language: Language;
    stream?: MediaStream;
    context?: AudioContext;
    node?: AudioWorkletNode;
    chunks: Float32Array[];
    finishing: boolean;
    flush?: () => void;
    timer?: number;
};
type Props = { t: DialogMessages; enabled: boolean; onText: (text: string) => void };

function release(session: Session) {
    window.clearTimeout(session.timer);
    session.stream?.getTracks().forEach((track) => track.stop());
    session.node?.disconnect();
    if (session.context && session.context.state !== "closed") void session.context.close().catch(() => undefined);
}

export function PushToTalk({ t, enabled, onText }: Props) {
    const [available, setAvailable] = useState(false);
    const [language, setLanguage] = useState<Language>("uk");
    const [notice, setNotice] = useState<"permission" | "microphone" | "service" | "language" | "empty" | null>(null);
    const [status, setStatus] = useState<"idle" | "requesting" | "recording" | "transcribing" | "error">("idle");
    const active = useRef<Session | null>(null);
    const onTextRef = useRef(onText);
    onTextRef.current = onText;

    const cancel = useCallback(() => {
        const session = active.current;
        active.current = null;
        if (session) { session.controller.abort(); release(session); }
        setStatus("idle");
        setNotice(null);
    }, []);

    useEffect(() => {
        const controller = new AbortController();
        void fetch("/api/stt", { signal: controller.signal, cache: "no-store" })
            .then((response) => response.ok ? response.json() as Promise<{ available?: boolean }> : null)
            .then((info) => { if (!controller.signal.aborted) setAvailable(info?.available === true); })
            .catch(() => undefined);
        return () => controller.abort();
    }, []);

    useEffect(() => {
        const hidden = () => { if (document.hidden) cancel(); };
        document.addEventListener("visibilitychange", hidden);
        return () => {
            document.removeEventListener("visibilitychange", hidden);
            const session = active.current;
            active.current = null;
            if (session) { session.controller.abort(); release(session); }
        };
    }, [cancel]);

    useEffect(() => { if (!enabled) cancel(); }, [enabled, cancel]);

    const finish = useCallback(async () => {
        const session = active.current;
        if (!session || session.finishing) return;
        if (!session.node || !session.context) { cancel(); return; }
        session.finishing = true;
        setStatus("transcribing");
        try {
            await new Promise<void>((resolve) => {
                const timer = window.setTimeout(resolve, 700);
                session.flush = () => { window.clearTimeout(timer); resolve(); };
                session.node?.port.postMessage("finish");
            });
            const rate = session.context.sampleRate;
            release(session);
            if (session.controller.signal.aborted) return;
            const wav = encodePcmWav(session.chunks, rate);
            session.chunks = [];
            const response = await fetch(`/api/stt?language=${session.language}`, {
                method: "POST", headers: { "Content-Type": "audio/wav" }, body: wav,
                signal: session.controller.signal, cache: "no-store",
            });
            if (!response.ok) {
                if (active.current === session) setNotice(response.status === 422 ? "language" : "service");
                throw new Error("Transcription failed");
            }
            const result: unknown = await response.json();
            if (typeof result !== "object" || result === null || !("text" in result) ||
                typeof result.text !== "string" || result.text.length > 600) throw new Error("Invalid response");
            if (active.current === session && result.text.trim()) onTextRef.current(result.text.trim());
            else if (active.current === session) setNotice("empty");
            if (active.current === session) setStatus("idle");
        } catch {
            if (active.current === session && !session.controller.signal.aborted) {
                setNotice((current) => current ?? "service");
                setStatus("error");
            }
        } finally {
            release(session);
            if (active.current === session) active.current = null;
        }
    }, [cancel]);

    const start = useCallback(async () => {
        if (!enabled || active.current) return;
        const session: Session = { controller: new AbortController(), language, chunks: [], finishing: false };
        active.current = session;
        setNotice(null);
        setStatus("requesting");
        try {
            const stream = await navigator.mediaDevices.getUserMedia({ audio: {
                channelCount: 1, echoCancellation: true, noiseSuppression: true,
            } });
            if (active.current !== session) { stream.getTracks().forEach((track) => track.stop()); return; }
            session.stream = stream;
            const context = new AudioContext();
            session.context = context;
            await context.audioWorklet.addModule("/pcm-capture.js");
            if (active.current !== session) { release(session); return; }
            const node = new AudioWorkletNode(context, "companion-pcm-capture");
            session.node = node;
            node.port.onmessage = (event: MessageEvent<{ chunk?: Float32Array; done?: boolean }>) => {
                if (active.current !== session) return;
                if (event.data.chunk instanceof Float32Array) session.chunks.push(event.data.chunk);
                if (event.data.done) {
                    if (session.flush) session.flush();
                    else void finish();
                }
            };
            const silent = context.createGain();
            silent.gain.value = 0;
            context.createMediaStreamSource(stream).connect(node).connect(silent).connect(context.destination);
            await context.resume();
            if (active.current !== session) { release(session); return; }
            setStatus("recording");
            session.timer = window.setTimeout(() => { void finish(); }, 16000);
        } catch (error) {
            release(session);
            if (active.current === session) {
                active.current = null;
                setNotice(error instanceof DOMException && error.name === "NotAllowedError" ? "permission" : "microphone");
                setStatus("error");
            }
        }
    }, [enabled, language, finish]);

    if (!available) return null;
    return (
        <fieldset className="dialog-voice">
            <legend>{t.sttTitle}</legend>
            <label>{t.sttLanguage}{" "}
                <select value={language} disabled={status === "requesting" || status === "recording" || status === "transcribing"}
                    onChange={(event) => {
                        const value = event.target.value;
                        if (value === "auto" || value === "uk" || value === "pl" || value === "en") {
                            setLanguage(value);
                            setNotice(null);
                            setStatus("idle");
                        }
                    }}>
                    <option value="uk">Українська</option>
                    <option value="pl">Polski</option>
                    <option value="en">English</option>
                    <option value="auto">{t.auto}</option>
                </select>
            </label>{" "}
            <button type="button" className="primary" disabled={!enabled || status === "transcribing"}
                onPointerDown={(event) => {
                    if (event.button !== 0) return;
                    event.currentTarget.setPointerCapture(event.pointerId);
                    void start();
                }}
                onPointerUp={() => { void finish(); }} onPointerCancel={cancel}
                onLostPointerCapture={() => { if (active.current && !active.current.finishing) void finish(); }}
                onKeyDown={(event) => {
                    if ((event.key === " " || event.key === "Enter") && !event.repeat) { event.preventDefault(); void start(); }
                }}
                onKeyUp={(event) => {
                    if (event.key === " " || event.key === "Enter") { event.preventDefault(); void finish(); }
                }} onBlur={() => { if (active.current && !active.current.finishing) cancel(); }}>
                {status === "recording" ? t.sttRecording : status === "transcribing" ? t.sttProcessing : t.sttHold}
            </button>{" "}
            {status !== "idle" && status !== "error" && <button type="button" onClick={cancel}>{t.cancel}</button>}
            <small role="status">{notice === "permission" ? t.sttPermission :
                notice === "microphone" ? t.sttMicrophone : notice === "service" ? t.sttService :
                notice === "language" ? t.sttUncertain : notice === "empty" ? t.sttEmpty :
                status === "error" ? t.sttError : t.sttHint}</small>
        </fieldset>
    );
}
