import type { HubMessages } from "../../localization/hubMessages";
import { messages } from "../../localization/messages";
import type { Locale } from "../../localization/messages";
import { physicalMessages } from "../../localization/physicalMessages";
import { maySubmit } from "../../contracts/physicalDevice";
import type { usePhysicalDevice } from "../device/usePhysicalDevice";
import { RobotFace } from "../face/RobotFace";
import { reactionExpression } from "../host/livePolicy";
import type { useHostState } from "../host/useHostState";
import { capabilityOf } from "../tests/robotTests";
import type { TestsSnapshot } from "../tests/robotTests";
import type { Look } from "./look";
import type { Page } from "./pages";

type Props = {
    t: HubMessages; locale: Locale; look: Look; tests: TestsSnapshot; open: (page: Page) => void;
    device: ReturnType<typeof usePhysicalDevice>; host: ReturnType<typeof useHostState>;
};

export function HomePage({ t, locale, look, tests, device, host, open }: Props) {
    const text = messages[locale], physical = physicalMessages[locale];
    const { status, pending, receipt } = device;
    const state = host.status === "online" ? host.state : null;
    const blocked = !state || state.isStopped || host.localHold;
    const expression = blocked ? "neutral" : reactionExpression(host.active);
    const allowed = (name: "idleMotion" | "headTouch" | "camera") => {
        const item = tests.status?.connected ? capabilityOf(tests.status, name) : undefined;
        return !item ? t.unknown : !item.advertised || !item.implemented ? t.unsupported : item.state === "on" ? t.on : t.off;
    };
    return (
        <div className="hub-columns">
            <div className="hub-column">
                <section className="panel" aria-labelledby="home-face">
                    <h2 id="home-face">{t.faceTitle}</h2>
                    <div className="face-frame">
                        <RobotFace key={host.active?.command.id ?? "idle"} expression={expression} initialExpression="neutral"
                            color={look.color} style={look.style} motion={look.motion && !blocked} label={`${text.face}: ${text[expression]}`} />
                    </div>
                    <p className="hub-face-name"><strong>{text[expression]}</strong></p>
                    <p className="muted small">{t.faceNote} <span className="tag planned">{t.needsBuild}</span></p>
                </section>
                <section className="panel" aria-labelledby="home-sleep">
                    <h2 id="home-sleep">{t.sleepTitle}</h2>
                    <ol className="sleep-steps">
                        <li><strong>{t.awake}</strong><span>{t.awakeHint}</span></li>
                        <li><strong>{t.drowsy}</strong><span>{t.drowsyHint}</span></li>
                        <li><strong>{t.asleep}</strong><span>{t.asleepHint}</span></li>
                    </ol>
                    <p className="muted small">{t.sleepNote} <span className="tag planned">{t.needsBuild}</span></p>
                </section>
            </div>
            <div className="hub-column">
                <section className="panel" aria-labelledby="home-actions">
                    <h2 id="home-actions">{t.actions}</h2>
                    <div className="choice-grid">
                        <button className="primary" disabled={!maySubmit(status, pending, "arm")} onClick={() => void device.submit("arm")}>{physical.arm}</button>
                        <button disabled={!maySubmit(status, pending, "greet")} onClick={() => void device.submit("greet")}>{physical.greet}</button>
                        <button onClick={() => open("chat")}>{t.talk}</button>
                        <button onClick={() => open("moves")}>{t.pages.moves}</button>
                    </div>
                    <p role="status" className="small">{pending ? physical.pending : receipt ? physical[receipt.result] : status?.connected ? null : physical.help}</p>
                </section>
                <section className="panel" aria-labelledby="home-talk">
                    <h2 id="home-talk">{t.talkFaces}</h2>
                    <p className="muted small">{physical.dialogHelp}</p>
                    <div className="choice-grid">
                        <button disabled={!maySubmit(status, pending, "dialog-on")} onClick={() => void device.submit("dialog-on")}>{physical.dialogOn}</button>
                        <button disabled={!maySubmit(status, pending, "dialog-off")} onClick={() => void device.submit("dialog-off")}>{physical.dialogOff}</button>
                    </div>
                </section>
                <section className="panel" aria-labelledby="home-allowed">
                    <h2 id="home-allowed">{t.allowed}</h2>
                    <dl className="facts">
                        {(["idleMotion", "headTouch", "camera"] as const).map((name) => (
                            <div key={name}><dt>{t[name]}</dt><dd>{allowed(name)}</dd></div>
                        ))}
                    </dl>
                </section>
                {state && (
                    <section className="panel" aria-labelledby="home-mood">
                        <h2 id="home-mood">{t.mood}</h2>
                        {(["mood", "boredom"] as const).map((name) => (
                            <div key={name} className="meter-line">
                                <span>{text[name]}</span><strong>{state[name]}/100</strong>
                                <meter min={0} max={100} value={state[name]} aria-label={text[name]} />
                            </div>
                        ))}
                    </section>
                )}
            </div>
        </div>
    );
}
