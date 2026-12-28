import { useEffect, useRef, useState } from "react";
import { getDeviceStatus, sendDeviceAction } from "../../services/physicalDeviceApi";
import { initialPhysicalSnapshot, PhysicalSession } from "./physicalSession";
import type { PhysicalAction } from "../../contracts/physicalDevice";

export function usePhysicalDevice() {
    const [snapshot, setSnapshot] = useState(initialPhysicalSnapshot);
    const current = useRef<PhysicalSession | null>(null);
    useEffect(() => {
        const session = new PhysicalSession({ read: getDeviceStatus, send: sendDeviceAction }, setSnapshot);
        current.current = session;
        const visibility = () => session.setVisible(!document.hidden);
        document.addEventListener("visibilitychange", visibility);
        visibility();
        return () => {
            document.removeEventListener("visibilitychange", visibility);
            current.current = null;
            session.dispose();
        };
    }, []);
    return {
        ...snapshot,
        submit: (action: PhysicalAction) => current.current?.submit(action),
        showFaces: (show: boolean) => current.current?.showFaces(show),
        cancelFaces: () => current.current?.cancelFaces(),
    };
}
