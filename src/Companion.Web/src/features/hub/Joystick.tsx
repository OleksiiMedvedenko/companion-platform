import { useEffect, useRef, useState } from "react";
import type { KeyboardEvent, PointerEvent } from "react";
import type { HubMessages } from "../../localization/hubMessages";
import type { usePhysicalDevice } from "../device/usePhysicalDevice";
import { useLiveView } from "./useLiveView";
import { keyPush, toRobot } from "./stick";
import type { Stick } from "./stick";
import { blocker } from "../tests/robotTests";
import type { TestId, TestsSnapshot } from "../tests/robotTests";

type Props = { t: HubMessages; device: ReturnType<typeof usePhysicalDevice>; tests: TestsSnapshot; run: (id: TestId) => void };
const middle: Stick = { x: 0, y: 0 };
// The head must be at rest: the robot takes no photo while its motors have power.
const settleMs = 600;

export function Joystick({ t, device, tests, run }: Props) {
    const { status, steer } = device;
    const [stick, setStick] = useState(middle);
    const [facing, setFacing] = useState(true);
    const [view, setView] = useState(false);
    const [turned, setTurned] = useState(false);
    const keys = useRef(new Set<string>());
    const problem = !status?.connected ? t.stickOffline : !status.stickSupported ? t.stickOld : !status.armed || status.muted ? t.stickOff : null;
    const camera = tests.status?.connected ? tests.status.camera.view : null;
    // An older robot takes a new photo after each stop instead.
    const live = camera !== null && camera !== "unsupported";
    const picture = useLiveView(view && live && !problem && tests.running !== "photo" ? status?.sessionId ?? null : null);
    const move = (next: Stick) => {
        const held = next.x !== 0 || next.y !== 0;
        setStick(next);
        steer(held && !problem ? toRobot(next, facing) : null);
        if (held && !problem) setTurned(true);
    };
    const release = () => { keys.current.clear(); setStick(middle); steer(null); };
    useEffect(() => () => steer(null), [steer]);
    useEffect(() => { if (problem) { keys.current.clear(); setStick(middle); steer(null); } }, [problem, steer]);

    const still = view && !live && turned && stick.x === 0 && stick.y === 0 && !problem && status?.robot?.move === "none" &&
        tests.running === null && blocker(tests, "photo") === null;
    useEffect(() => {
        if (!still) return;
        const timer = window.setTimeout(() => { setTurned(false); run("photo"); }, settleMs);
        return () => window.clearTimeout(timer);
    }, [still, run]);

    const follow = (event: PointerEvent<HTMLDivElement>) => {
        const box = event.currentTarget.getBoundingClientRect();
        const reach = box.width / 2 - 32;
        const x = (event.clientX - box.left - box.width / 2) / reach, y = (box.top + box.height / 2 - event.clientY) / reach;
        const far = Math.max(1, Math.hypot(x, y));
        move(Math.hypot(x, y) < .12 ? middle : { x: x / far, y: y / far });
    };
    const press = (event: KeyboardEvent, down: boolean) => {
        if (!event.key.startsWith("Arrow")) return;
        event.preventDefault();
        if (event.repeat) return;
        if (down) keys.current.add(event.key); else keys.current.delete(event.key);
        move(keyPush(keys.current));
    };
    return (
        <article className="test-card" aria-labelledby="stick-title">
            <h3 id="stick-title">{t.stickTitle}</h3>
            <p className="muted" id="stick-hint">{t.stickHint}</p>
            <div className="stick" role="application" tabIndex={0} aria-labelledby="stick-title" aria-describedby="stick-hint" aria-disabled={problem !== null}
                onPointerDown={(event) => { if (problem) return; event.currentTarget.setPointerCapture(event.pointerId); follow(event); }}
                onPointerMove={(event) => { if (event.currentTarget.hasPointerCapture(event.pointerId)) follow(event); }}
                onPointerUp={release} onPointerCancel={release} onLostPointerCapture={release}
                onKeyDown={(event) => press(event, true)} onKeyUp={(event) => press(event, false)} onBlur={release}>
                <i style={{ transform: `translate(${stick.x * 58}px, ${-stick.y * 58}px)` }} />
            </div>
            <label className="toggle">
                <input type="checkbox" checked={facing} onChange={(event) => { release(); setFacing(event.target.checked); }} />
                {t.stickFacing}
            </label>
            <label className="toggle">
                <input type="checkbox" checked={view} onChange={(event) => { setTurned(false); setView(event.target.checked); }} />
                {live ? t.stickLive : t.stickView}
            </label>
            {view && live && (
                <figure className="live-view" data-state={picture.state}>
                    {picture.url ? <img src={picture.url} alt={t.stickLiveAlt} width={320} height={240} /> : <div aria-hidden="true" />}
                    <figcaption role="status">{picture.state === "on" ? t.stickLiveOn : picture.state === "failed" ? t.stickLiveFailed : problem ? "" : t.stickLiveWait}</figcaption>
                </figure>
            )}
            {view && !live && <p className="muted small">{t.stickViewHint}</p>}
            <p role="status" className="muted small">{problem ?? (status?.robot?.move === "steer" ? t.moves.steer : "")}</p>
        </article>
    );
}
