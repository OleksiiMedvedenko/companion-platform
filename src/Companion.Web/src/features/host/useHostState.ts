import { useEffect, useRef, useState } from "react";
import { getPetState, sendSimulationEvent } from "../../services/companionApi";
import type { EventType } from "../../contracts/simulation";
import { initialSnapshot, LiveSession } from "./liveSession";

export function useHostState(enabled: boolean) {
    const [host, setHost] = useState(initialSnapshot);
    const session = useRef<LiveSession | null>(null);
    useEffect(() => {
        const current = new LiveSession(
            { read: getPetState, send: sendSimulationEvent },
            setHost,
        );
        session.current = current;
        return () => {
            current.dispose();
            session.current = null;
        };
    }, []);
    useEffect(() => {
        const current = session.current;
        if (!current) return;
        const onVisibility = () => current.setHidden(!enabled || document.hidden);
        document.addEventListener("visibilitychange", onVisibility);
        onVisibility();
        return () => document.removeEventListener("visibilitychange", onVisibility);
    }, [enabled]);
    return {
        ...host,
        submit: (type: EventType, zone?: 1 | 2 | 3) => session.current?.submit(type, zone),
    };
}
