import type { HubMessages } from "../../localization/hubMessages";
import type { usePhysicalDevice } from "../device/usePhysicalDevice";
import type { useHostState } from "../host/useHostState";
import type { TestsSnapshot } from "../tests/robotTests";
import { canStart, readyLines } from "./readiness";
import { useReadiness } from "./useReadiness";

type Props = {
    t: HubMessages; tests: TestsSnapshot;
    device: ReturnType<typeof usePhysicalDevice>; host: ReturnType<typeof useHostState>;
};
const marks = { ok: "✓", wait: "…", warn: "!", bad: "✕" } as const;

// Studio reads everything by itself. Only the button acts on the robot.
export function ReadyPanel({ t, tests, device, host }: Props) {
    const ready = useReadiness(host.status === "online");
    const { status, facesWanted } = device;
    const lines = readyLines({
        pc: host.status, held: host.state !== null && (host.state.isStopped || host.localHold), host: ready,
        robot: status && { connected: status.connected, faces: status.expressionsSupported },
        capabilities: tests.status?.connected ? tests.status.supported && device.status?.sceneSupported !== false : null, disabled: device.connection === "disabled",
    });
    const started = status?.armed === true && status.dialogExpressions;
    const possible = canStart(lines);
    const days = ready?.pairingDays ?? 0;
    return (
        <section className="panel ready" aria-labelledby="home-ready">
            <h2 id="home-ready">{t.ready.title}</h2>
            <ul className="ready-lines">
                {lines.map(({ id, state, advice }) => (
                    <li key={id} data-line={id} data-state={state}>
                        <i aria-hidden="true">{marks[state]}</i>
                        <div>
                            <strong>{t.ready.lines[id]}</strong><span className="ready-state">{t.ready.states[state]}</span>
                            {advice && <p className="small">{t.ready.advice[advice].replace("{days}", String(days))}</p>}
                        </div>
                    </li>
                ))}
            </ul>
            <button className="primary" disabled={!possible || started || facesWanted || device.pending !== null} onClick={() => device.showFaces(true)}>{t.ready.start}</button>
            <p role="status" className="small">{started ? t.ready.started : facesWanted ? t.facesStarting : device.facesFailed ? t.facesFailed : possible ? t.ready.startHint : t.ready.notYet}</p>
        </section>
    );
}
