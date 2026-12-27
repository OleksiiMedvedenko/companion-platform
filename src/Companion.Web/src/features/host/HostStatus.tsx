import { useState } from "react";
import type { Messages } from "../../localization/messages";
import { RobotFace } from "../face/RobotFace";
import type { Look } from "../hub/look";
import { reactionExpression } from "./livePolicy";
import type { useHostState } from "./useHostState";

type Props = { t: Messages; host: ReturnType<typeof useHostState>; look: Look };

// Simulated events for the pet state of the Host. Mute, Stop and Resume are in the bar at the top.
export function HostStatus({ t, host, look }: Props) {
    const [zone, setZone] = useState<1 | 2 | 3>(1);
    const state = host.state;
    const online = host.status === "online" && state !== null;
    const blocked = !online || state.isStopped || host.localHold;
    const active = blocked ? null : host.active;
    const expression = reactionExpression(active);
    const eventDisabled = blocked || host.pending;
    const output = !online ? t[host.status] : state.isStopped ? t.stopped :
        host.localHold ? t.localHold : state.isMuted ? t.muted : t.ready;

    return (
        <div className="host-panel">
            <div className="lab-grid">
                <div className="face-column">
                    <button className="face-frame" disabled={eventDisabled}
                        onClick={() => void host.submit("sensor.head_touch", zone)}
                        aria-label={t.touch}>
                        <RobotFace
                            key={active?.command.id ?? (blocked ? "blocked" : "idle")}
                            expression={expression}
                            initialExpression="neutral"
                            color={look.color}
                            style={look.style}
                            motion={look.motion && !blocked}
                            label={`${t.face}: ${t[expression]}`}
                        />
                    </button>
                    <div className="face-footer">
                        <span className="expression-status" role="status">{output}</span>
                        <button className="primary" disabled={eventDisabled}
                            onClick={() => void host.submit("sensor.head_touch", zone)}>
                            {t.touch} ♡
                        </button>
                    </div>
                    <p className="muted small">{t.liveHint}</p>
                </div>
                <div className="controls">
                    <fieldset>
                        <legend>{t.events}</legend>
                        <label className="live-zone">
                            {t.zone}
                            <select value={zone} disabled={eventDisabled} onChange={(event) => {
                                const value = Number(event.target.value);
                                if (value === 1 || value === 2 || value === 3) setZone(value);
                            }}>
                                <option value={1}>1</option>
                                <option value={2}>2</option>
                                <option value={3}>3</option>
                            </select>
                        </label>
                        <div className="choice-grid">
                            <button disabled={eventDisabled} onClick={() => void host.submit("desktop.login")}>
                                {t.loginEvent}
                            </button>
                            <button disabled={eventDisabled} onClick={() => void host.submit("simulation.idle_check")}>
                                {t.idleEvent}
                            </button>
                        </div>
                    </fieldset>
                </div>
            </div>
            {state ? (
                <div className="metrics live-metrics">
                    <div>
                        <p>{t.mood}</p><strong>{state.mood}<small>/100</small></strong>
                        <meter min={0} max={100} value={state.mood} aria-label={t.mood} />
                    </div>
                    <div>
                        <p>{t.boredom}</p><strong>{state.boredom}<small>/100</small></strong>
                        <meter min={0} max={100} value={state.boredom} aria-label={t.boredom} />
                    </div>
                    <div>
                        <p>{t.mode}</p><strong className="metric-text">{t.simulated} · {t.guest}</strong>
                        <p>{t.revision}: {state.revision}</p>
                    </div>
                    <div>
                        <p>{t.output}</p><strong className="metric-text">{output}</strong>
                        <p>{t.generation}: {state.outputGeneration}</p>
                        <p>{t.expression}: {t[state.emotion]}</p>
                    </div>
                </div>
            ) : <p className="host-empty">{t.hostHelp}</p>}
            <div className="event-receipt" role="status">
                <strong>{t.lastEvent}</strong>
                {host.pending && <p>{t.sending}</p>}
                {host.failed && <p className="request-error">{t.eventError}</p>}
                {host.last && <>
                    <p><code>{host.last.event.type}</code> · {t[host.last.outcome]}</p>
                    {host.last.idle && <p>{t[host.last.idle]}</p>}
                    <p className="muted small">ID: <code>{host.last.event.id}</code></p>
                    <p className="muted small">Correlation ID: <code>{host.last.event.correlationId}</code></p>
                </>}
                {active && <p>{t.activeCommand}: <code>{active.command.payload.animation}</code> · TTL {active.command.ttlMs} ms</p>}
                {!host.last && !host.pending && !host.failed && <p className="muted">{t.noEvents}</p>}
            </div>
        </div>
    );
}
