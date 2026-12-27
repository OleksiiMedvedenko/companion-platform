import type { Locale } from "../../localization/messages.ts";
import type { TestMessages } from "../../localization/testMessages.ts";
import { capabilityOf, isCameraUnsure, testIds } from "./robotTests.ts";
import type { TestId, TestResult, TestsSnapshot } from "./robotTests.ts";

export function fill(template: string, values: Record<string, string | number>): string {
    return template.replace(/\{(\w+)\}/g, (match, key: string) => String(values[key] ?? match));
}

export function linkText(t: TestMessages, { link, status }: TestsSnapshot): string {
    return link !== "ready" ? t[link] : status?.connected ? t.connected : t.disconnected;
}

export function nextText(t: TestMessages, { link, status }: TestsSnapshot): string {
    if (link === "checking") return t.nextChecking;
    if (link === "disabled") return t.nextDisabled;
    if (link === "offline" || !status) return t.nextOffline;
    if (!status.connected) return status.simulated ? t.nextSimulatorGone : t.nextRobotGone;
    return !status.supported ? t.nextOldRobot : status.simulated ? t.nextSimulator : t.nextRobot;
}

export function activityText(t: TestMessages, { status }: TestsSnapshot): string | null {
    if (!status?.connected) return null;
    if (status.stop === "pending") return t.stopSending;
    if (isCameraUnsure(status)) return t.problems.cameraUnsure.what;
    const on = (["headTouch", "camera", "motion", "idleMotion"] as const).filter((name) => ["on", "pending", "uncertain"].includes(capabilityOf(status, name)?.state ?? "off"));
    if (on.length > 0) return fill(t.nowOn, { list: on.map((name) => t[name]).join(", ") });
    return status.armed ? t.awake : t.allOff;
}

export function resultText(t: TestMessages, locale: Locale, id: TestId, result: TestResult): string {
    if (result.outcome === "stopped") return t.stoppedText;
    if (result.outcome === "failed") return t.problems[result.problem].what;
    const { zone, heldMs, alive } = result.facts;
    if (alive === false) return t.aliveEnded;
    if (zone === undefined || heldMs === undefined) return t.tests[id].passed;
    const time = new Intl.NumberFormat(locale, { maximumFractionDigits: 1 }).format(heldMs / 1000);
    return `${t.tests[id].passed} ${fill(t.touchFacts, { zone, time })}`;
}

// Results only. No identifiers, addresses or images can get in here.
export function summaryText(t: TestMessages, locale: Locale, snapshot: TestsSnapshot, date: Date): string | null {
    if (snapshot.simulated === null || !testIds.some((id) => snapshot.cards[id].result)) return null;
    const when = new Intl.DateTimeFormat(locale, { dateStyle: "short", timeStyle: "short" }).format(date);
    return [`${t.summaryHeading}, ${when}`, snapshot.simulated ? t.simulator : t.real, ...testIds.map((id) => {
        const { result } = snapshot.cards[id];
        return `${t.tests[id].title}: ${result ? `${t[result.outcome].toLocaleLowerCase(locale)}. ${resultText(t, locale, id, result)}` : t.notRun}`;
    })].join("\n");
}
