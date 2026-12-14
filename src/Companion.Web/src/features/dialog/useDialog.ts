import { useEffect, useRef, useState } from "react";
import { getPetState } from "../../services/companionApi";
import { sendDialog } from "../../services/dialogApi";
import type { DialogSettings } from "../../contracts/dialog";
import { DialogSession, initialDialog } from "./dialogSession";

export function useDialog(generation: number | null) {
    const [snapshot, setSnapshot] = useState(initialDialog);
    const session = useRef<DialogSession | null>(null);
    useEffect(() => {
        const current = new DialogSession({ send: sendDialog, read: getPetState }, setSnapshot);
        session.current = current;
        return () => {
            current.dispose();
            session.current = null;
        };
    }, []);
    useEffect(() => {
        const current = session.current;
        const sync = () => current?.setPermission(document.hidden ? null : generation);
        sync();
        document.addEventListener("visibilitychange", sync);
        return () => {
            current?.setPermission(null);
            document.removeEventListener("visibilitychange", sync);
        };
    }, [generation]);
    return {
        ...snapshot,
        send: (text: string, settings: DialogSettings) => session.current?.send(text, settings),
        cancel: () => session.current?.cancel(),
        clear: () => session.current?.clear(),
    };
}
