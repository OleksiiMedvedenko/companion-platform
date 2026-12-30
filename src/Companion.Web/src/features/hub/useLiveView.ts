import { useEffect, useRef, useState } from "react";
import { nextFrame, requestCapability } from "../../services/capabilityApi";
import { LiveView, viewOff } from "./liveView";

const transport = {
    start: (session: string) => requestCapability("camera/view/start", session),
    stop: (session: string) => requestCapability("camera/view/stop", session),
    next: nextFrame,
};
const images = { create: (picture: Blob) => URL.createObjectURL(picture), revoke: (url: string) => URL.revokeObjectURL(url) };
const sleep = (milliseconds: number) => new Promise<void>((resolve) => setTimeout(resolve, milliseconds));

// Runs while `session` is given and the tab is visible.
export function useLiveView(session: string | null) {
    const [snapshot, setSnapshot] = useState(viewOff);
    const view = useRef<LiveView | null>(null);
    useEffect(() => {
        const live = new LiveView(transport, setSnapshot, images, sleep);
        view.current = live;
        return () => { live.stop(); view.current = null; };
    }, []);
    useEffect(() => {
        if (!session) return;
        const follow = () => { if (document.hidden) view.current?.stop(); else void view.current?.start(session); };
        follow();
        document.addEventListener("visibilitychange", follow);
        return () => { document.removeEventListener("visibilitychange", follow); view.current?.stop(); };
    }, [session]);
    return snapshot;
}
