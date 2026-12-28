import type { RobotReport } from "../../contracts/physicalDevice.ts";

export type Moment = { at: number; report: RobotReport };
export const historyLength = 8;

// The last things the robot said about itself, newest first. Only in memory.
export function remember(history: readonly Moment[], report: RobotReport | null, at: number): readonly Moment[] {
    const last = history[0]?.report;
    if (!report || (last && (Object.keys(report) as (keyof RobotReport)[]).every((key) => report[key] === last[key]))) return history;
    return [{ at, report }, ...history].slice(0, historyLength);
}
