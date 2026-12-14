import type { Messages } from "../../localization/messages";
import { useHostState } from "./useHostState";

export function HostStatus({ t }: { t: Messages }) {
    const host = useHostState();
    return (
        <section className="panel host-panel" aria-labelledby="host-title">
            <div className="section-heading">
                <div>
                    <p className="eyebrow">02 / API</p>
                    <h2 id="host-title">{t.host}</h2>
                    <p className="muted">{t.hostHint}</p>
                </div>
                <span className={`tag ${host.status}`} role="status">
                    {t[host.status]}
                </span>
            </div>
            {host.state ? (
                <div className="metrics">
                    <div>
                        <p>{t.mood}</p>
                        <strong>
                            {host.state.mood}
                            <small>/100</small>
                        </strong>
                        <meter
                            min={0}
                            max={100}
                            value={host.state.mood}
                            aria-label={t.mood}
                        />
                    </div>
                    <div>
                        <p>{t.boredom}</p>
                        <strong>
                            {host.state.boredom}
                            <small>/100</small>
                        </strong>
                        <meter
                            min={0}
                            max={100}
                            value={host.state.boredom}
                            aria-label={t.boredom}
                        />
                    </div>
                    <div>
                        <p>{t.mode}</p>
                        <strong className="metric-text">
                            {t.simulated} · {t.guest}
                        </strong>
                        <p>
                            {t.revision}: {host.state.revision}
                        </p>
                    </div>
                    <div>
                        <p>{t.output}</p>
                        <strong className="metric-text">
                            {host.state.isStopped
                                ? t.stopped
                                : host.state.isMuted
                                  ? t.muted
                                  : t.ready}
                        </strong>
                        <p>
                            {t.expression}: {t[host.state.emotion]}
                        </p>
                    </div>
                </div>
            ) : (
                <p className="host-empty">{t.hostHelp}</p>
            )}
        </section>
    );
}
