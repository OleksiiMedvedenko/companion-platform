import { useCallback, useEffect, useRef, useState } from "react";
import { getDeviceStatus, sendDeviceAction } from "../../services/physicalDeviceApi";
import type { Look } from "../hub/look";
import { SceneLink } from "./sceneLink";
import type { Push } from "./sceneLink";
import { initialPhysicalSnapshot, PhysicalSession } from "./physicalSession";
import type { PhysicalAction } from "../../contracts/physicalDevice";

export function usePhysicalDevice(look: Look) {
    const [snapshot, setSnapshot] = useState(initialPhysicalSnapshot);
    const current = useRef<PhysicalSession | null>(null);
    const scene = useRef<SceneLink | null>(null);
    useEffect(() => {
        const link = new SceneLink((action, session) => sendDeviceAction(action, session, AbortSignal.timeout(3000)));
        scene.current = link;
        const session = new PhysicalSession({ read: getDeviceStatus, send: sendDeviceAction }, (next) => {
            setSnapshot(next);
            link.follow(next.status);
        });
        current.current = session;
        const visibility = () => session.setVisible(!document.hidden);
        document.addEventListener("visibilitychange", visibility);
        visibility();
        return () => {
            document.removeEventListener("visibilitychange", visibility);
            current.current = null;
            session.dispose();
            scene.current = null;
            link.dispose();
        };
    }, []);
    useEffect(() => { scene.current?.wear(look); }, [look]);
    const voice = useCallback((speaking: boolean) => scene.current?.voice(speaking), []);
    const steer = useCallback((push: Push | null) => scene.current?.steer(push), []);
    return {
        ...snapshot,
        voice,
        steer,
        submit: (action: PhysicalAction) => current.current?.submit(action),
        showFaces: (show: boolean) => current.current?.showFaces(show),
        cancelFaces: () => current.current?.cancelFaces(),
    };
}
