import type { HubMessages } from "../../localization/hubMessages";
import { messages } from "../../localization/messages";
import type { Locale } from "../../localization/messages";
import { physicalMessages } from "../../localization/physicalMessages";
import type { usePhysicalDevice } from "../device/usePhysicalDevice";
import { HostStatus } from "../host/HostStatus";
import type { useHostState } from "../host/useHostState";
import type { Look } from "./look";

type Props = {
    t: HubMessages; locale: Locale; setLocale: (locale: Locale) => void; look: Look;
    device: ReturnType<typeof usePhysicalDevice>; host: ReturnType<typeof useHostState>;
};

export function SettingsPage({ t, locale, setLocale, look, device, host }: Props) {
    const text = messages[locale], physical = physicalMessages[locale];
    const robot = device.status?.connected ? device.status : null;
    const number = new Intl.NumberFormat(locale);
    const memory = (bytes: number | null | undefined) => bytes == null ? physical.none : `${number.format(bytes)} B`;
    const facts: [string, string | number][] = [
        [physical.taps, robot?.touchCount ?? physical.none], [physical.reactions, robot?.lcdReactionsApplied ?? physical.none],
        [physical.heap, memory(robot?.freeHeap)], [physical.psram, memory(robot?.freePsram)],
        [physical.ack, robot?.lastDisplayAck ? physical[robot.lastDisplayAck] : physical.none],
        [text.revision, host.state?.revision ?? physical.none], [text.generation, host.state?.outputGeneration ?? physical.none],
    ];
    return (
        <>
            <section className="panel">
                <label className="locale">
                    {text.language}
                    <select value={locale} onChange={(event) => {
                        const value = event.target.value;
                        if (value === "en-US" || value === "pl-PL" || value === "uk-UA") setLocale(value);
                    }}>
                        <option value="en-US">English</option>
                        <option value="pl-PL">Polski</option>
                        <option value="uk-UA">Українська</option>
                    </select>
                </label>
            </section>
            <details className="panel">
                <summary>{t.simulation}</summary>
                <p className="muted">{t.simulationHint}</p>
                <HostStatus t={text} host={host} look={look} />
            </details>
            <details className="panel">
                <summary>{t.technical}</summary>
                <p className="muted">{t.technicalHint}</p>
                <dl className="facts">{facts.map(([name, value]) => <div key={name}><dt>{name}</dt><dd>{value}</dd></div>)}</dl>
                <p className="muted small">{physical.safety}</p>
            </details>
        </>
    );
}
