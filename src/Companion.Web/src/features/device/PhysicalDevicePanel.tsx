import { maySubmit } from "../../contracts/physicalDevice";
import { physicalMessages } from "../../localization/physicalMessages";
import { messages } from "../../localization/messages";
import type { Locale } from "../../localization/messages";
import { expressions } from "../face/faceModel";
import { usePhysicalDevice } from "./usePhysicalDevice";

export function PhysicalDevicePanel({ locale }: { locale: Locale }) {
    const t = physicalMessages[locale];
    const labels = messages[locale];
    const device = usePhysicalDevice();
    const status = device.status;
    const connected = status?.connected === true;
    const connection = device.connection === "available" ? (connected ? t.connected : t.disconnected) : t[device.connection];
    const number = new Intl.NumberFormat(locale);
    const memory = (bytes: number | null | undefined) => bytes == null ? t.none : `${number.format(bytes)} B`;
    return (
        <section className="panel host-panel" aria-labelledby="physical-title">
            <div className="section-heading">
                <div>
                    <h2 id="physical-title">{t.title}</h2>
                    <p className="muted">{connected && status.expressionsSupported ? t.extendedHint : t.hint}</p>
                </div>
                <span className={`tag ${connected ? "online" : "offline"}`} role="status">{connection}</span>
            </div>
            <div className="metrics physical-metrics">
                <div><p>{t.taps}</p><strong>{connected ? status.touchCount : t.none}</strong></div>
                <div><p>{t.reactions}</p><strong>{connected ? status.lcdReactionsApplied : t.none}</strong></div>
                <div><p>{t.heap}</p><strong className="metric-text">{connected ? memory(status.freeHeap) : t.none}</strong></div>
                <div><p>{t.psram}</p><strong className="metric-text">{connected ? memory(status.freePsram) : t.none}</strong></div>
                <div><p>{t.ack}</p><strong className="metric-text">{connected && status.lastDisplayAck ? t[status.lastDisplayAck] : t.none}</strong></div>
            </div>
            <div className="physical-controls">
                <p className="muted" role="status">{connected ? `${status.armed ? t.armed : t.disarmed} · ${status.muted ? t.muted : t.unmuted}` : t.help}</p>
                <div className="physical-actions">
                    <button className="primary" disabled={!maySubmit(status, device.pending, "arm")} onClick={() => void device.submit("arm")}>{t.arm}</button>
                    <button disabled={!maySubmit(status, device.pending, "greet")} onClick={() => void device.submit("greet")}>{t.greet}</button>
                    <button className="stop-output" disabled={!maySubmit(status, device.pending, "stop")} onClick={() => void device.submit("stop")}>{t.stop}</button>
                </div>
                <div role="status" className="small">
                    {device.pending ? t.pending : device.receipt ? t[device.receipt.result] : null}
                </div>
                <div className="physical-expressions">
                    <h3>{t.dialogTitle}</h3>
                    <p className="muted small">{t.dialogHelp}</p>
                    <div className="physical-actions">
                        <button disabled={!maySubmit(status, device.pending, "dialog-on")} onClick={() => void device.submit("dialog-on")}>{t.dialogOn}</button>
                        <button disabled={!maySubmit(status, device.pending, "dialog-off")} onClick={() => void device.submit("dialog-off")}>{t.dialogOff}</button>
                    </div>
                </div>
                <div className="physical-expressions">
                    <h3>{t.expressionTitle}</h3>
                    <p className="muted small">{status?.expressionsSupported ? t.expressionHelp : t.expressionUnavailable}</p>
                    <div className="choice-grid physical-pose-grid">
                        {expressions.map((pose) => (
                            <button key={pose} disabled={!maySubmit(status, device.pending, `expression/${pose}`)}
                                onClick={() => void device.submit(`expression/${pose}`)}>{labels[pose]}</button>
                        ))}
                    </div>
                    <p role="status" className="small">
                        {status?.lastExpression
                            ? `${t.lastExpression}: ${labels[status.lastExpression.pose]} · ${t[status.lastExpression.result]}`
                            : null}
                    </p>
                </div>
                <p className="muted small">{t.safety}</p>
            </div>
        </section>
    );
}
