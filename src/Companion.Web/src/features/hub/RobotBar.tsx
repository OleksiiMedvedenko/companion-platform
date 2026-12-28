import { useEffect } from "react";
import type { HubMessages } from "../../localization/hubMessages";
import { messages } from "../../localization/messages";
import type { Locale } from "../../localization/messages";
import { physicalMessages } from "../../localization/physicalMessages";
import { testMessages } from "../../localization/testMessages";
import type { usePhysicalDevice } from "../device/usePhysicalDevice";
import type { useHostState } from "../host/useHostState";
import type { TestsSnapshot } from "../tests/robotTests";
import { linkText } from "../tests/testTexts";

const stopTexts = { idle: "stopHint", sending: "stopSending", stopped: "stopStopped", nothing: "stopNothing", unconfirmed: "stopUnconfirmed", cameraUnsure: "stopCameraUnsure" } as const;

function ModeIcon({ simulated }: { simulated: boolean | null }) {
    return (
        <svg className="mode-icon" viewBox="0 0 32 32" aria-hidden="true">
            {simulated === true ? (
                <path d="M4 6h24v16H4zM11 27h10M16 22v5M12 11l-3 3 3 3M20 11l3 3-3 3" />
            ) : simulated === false ? (
                <path d="M7 10h18v13H7zM16 10V5M12 15v3M20 15v3M4 14v5M28 14v5M12 27h8" />
            ) : <path d="M12 12a4 4 0 1 1 5.5 3.7c-1.1.5-1.5 1.2-1.5 2.8M16 23v.5" />}
        </svg>
    );
}

type Props = {
    t: HubMessages; locale: Locale; tests: TestsSnapshot;
    device: ReturnType<typeof usePhysicalDevice>; host: ReturnType<typeof useHostState>;
    stop: () => void;
};

// The same on every page: which robot, its state, and the one Stop of Studio.
export function RobotBar({ t, locale, tests, device, host, stop }: Props) {
    const text = testMessages[locale], physical = physicalMessages[locale], common = messages[locale];
    // Taken from the Host only. Without a current answer the bar does not guess.
    const simulated = tests.status?.simulated ?? null;
    const mode = simulated === null ? "unknown" : simulated ? "simulator" : "real";
    const robot = device.status?.connected ? device.status : null;
    const state = host.state;
    const online = host.status === "online" && state !== null;
    const held = online && (state.isStopped || host.localHold);
    const active = tests.running && tests.cards[tests.running].steps.find((step) => step.state === "active");
    const progress = tests.running && active
        ? active.id === "touch" ? (simulated ? text.touchSimulator : text.touchRobot) : `${text.tests[tests.running].title}: ${text.steps[active.id]}…`
        : null;
    const resumed = online && !held && (tests.stop === "stopped" || tests.stop === "nothing");
    const note = progress ?? (tests.stop === "idle" || resumed ? null : text[stopTexts[tests.stop]]);
    const stoppable = tests.running !== null || tests.photo !== null;
    useEffect(() => {
        if (!stoppable) return;
        const escape = (event: KeyboardEvent) => { if (event.key === "Escape") stop(); };
        window.addEventListener("keydown", escape);
        return () => window.removeEventListener("keydown", escape);
    });
    return (
        <header className="robot-bar" data-mode={mode}>
            <div className="robot-line">
                <div className="test-mode">
                    <ModeIcon simulated={simulated} />
                    <div>
                        <strong>{text[mode]}</strong>
                        <span className="link-state" data-connected={robot !== null} role="status">
                            {device.connection === "disabled" ? physical.disabled : linkText(text, tests)}
                        </span>
                    </div>
                </div>
                <ul className="robot-facts">
                    {robot && <li>{(tests.status?.connected ? tests.status.armed : robot.armed) ? physical.armed : physical.disarmed}</li>}
                    {online && <li>{state.isMuted ? physical.muted : physical.unmuted}</li>}
                    <li><span>{t.pc}: </span><span className={`tag ${host.status}`} role="status">{common[host.status]}</span></li>
                </ul>
                <div className="robot-actions">
                    {held && <button className="primary" disabled={host.pending} onClick={() => void host.submit("control.resume")}>{t.resume}</button>}
                    <button disabled={!online || host.pending} onClick={() => void host.submit(state?.isMuted ? "control.unmute" : "control.mute")}>
                        {state?.isMuted ? common.unmute : common.mute}
                    </button>
                    <button className="big-stop" onClick={stop} title={text.stopHint}>{text.stop}</button>
                </div>
            </div>
            <div role="status" className="stop-state" data-state={tests.running ? "running" : tests.stop}>
                {note && <p>{note}</p>}
                {held && <p>{t.resumeHint}</p>}
                {host.failed && <p className="request-error">{common.eventError}</p>}
            </div>
        </header>
    );
}
