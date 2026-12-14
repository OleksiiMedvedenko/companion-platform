import type { PetState } from "../../contracts/petState.ts";
import { createEvent } from "../../contracts/simulation.ts";
import type { EventType, SimulationEvent, SimulationResult } from "../../contracts/simulation.ts";
import { retainReaction, selectReaction } from "./livePolicy.ts";
import type { ActiveReaction } from "./livePolicy.ts";
import { pollDelay } from "./pollTiming.ts";
import { idleDiagnostic } from "./idleDiagnostic.ts";
import type { IdleDiagnostic } from "./idleDiagnostic.ts";

export type LiveSnapshot = {
    status: "checking" | "offline" | "online";
    state: PetState | null;
    active: ActiveReaction | null;
    pending: boolean;
    stopping: boolean;
    localHold: boolean;
    last: {
        event: SimulationEvent;
        outcome: SimulationResult["outcome"];
        idle: IdleDiagnostic | null;
    } | null;
    failed: boolean;
};
export type LiveTransport = {
    read: (signal: AbortSignal) => Promise<PetState>;
    send: (event: SimulationEvent, signal: AbortSignal) => Promise<SimulationResult>;
};

export const initialSnapshot: LiveSnapshot = {
    status: "checking", state: null, active: null, pending: false,
    stopping: false, localHold: false, last: null, failed: false,
};

export class LiveSession {
    private snapshot = initialSnapshot;
    private transport: LiveTransport;
    private publish: (snapshot: LiveSnapshot) => void;
    private lifecycle = new AbortController();
    private pollAbort: AbortController | null = null;
    private pollTimer: ReturnType<typeof setTimeout> | undefined;
    private expiryTimer: ReturnType<typeof setTimeout> | undefined;
    private pending = new Set<EventType>();
    private generation = 0;
    private failures = 0;
    private hidden = false;

    constructor(transport: LiveTransport, publish: (snapshot: LiveSnapshot) => void) {
        this.transport = transport;
        this.publish = publish;
    }

    private update(patch: Partial<LiveSnapshot>): void {
        if (this.lifecycle.signal.aborted) return;
        this.snapshot = { ...this.snapshot, ...patch };
        this.publish(this.snapshot);
    }

    private clearReaction(): void {
        clearTimeout(this.expiryTimer);
        this.update({ active: null });
    }

    private cancelPoll(): void {
        clearTimeout(this.pollTimer);
        this.pollAbort?.abort();
        this.pollAbort = null;
    }

    private schedule(): void {
        clearTimeout(this.pollTimer);
        if (this.lifecycle.signal.aborted || this.pending.size || this.hidden) return;
        const delay = this.snapshot.active ? 350 : pollDelay(this.failures);
        this.pollTimer = setTimeout(() => { void this.refresh(); }, delay);
    }

    async refresh(): Promise<void> {
        if (this.lifecycle.signal.aborted || this.pending.size || this.hidden) return;
        this.cancelPoll();
        const controller = new AbortController();
        this.pollAbort = controller;
        try {
            const state = await this.transport.read(AbortSignal.any([
                this.lifecycle.signal, controller.signal, AbortSignal.timeout(1500),
            ]));
            if (controller.signal.aborted || this.lifecycle.signal.aborted) return;
            this.failures = 0;
            this.update({ status: "online", state, active: retainReaction(
                this.snapshot.active, state, performance.now(),
            ) });
        } catch {
            if (controller.signal.aborted || this.lifecycle.signal.aborted) return;
            this.failures++;
            this.clearReaction();
            this.update({ status: "offline", state: null });
        } finally {
            if (this.pollAbort === controller) {
                this.pollAbort = null;
                this.schedule();
            }
        }
    }

    async submit(type: EventType, zone: 1 | 2 | 3 = 1): Promise<void> {
        const stop = type === "control.stop";
        const resume = type === "control.resume";
        const state = this.snapshot.state;
        if (this.lifecycle.signal.aborted || this.hidden || !state ||
            this.snapshot.status !== "online" || this.pending.has("control.stop") ||
            (!stop && this.pending.size > 0) ||
            (!type.startsWith("control.") && (state.isStopped || this.snapshot.localHold))) return;
        if (resume && !state.isStopped && !this.snapshot.localHold) return;
        const event = createEvent(type, zone);
        const ticket = ++this.generation;
        this.pending.add(type);
        this.cancelPoll();
        this.clearReaction();
        this.update({ pending: true, stopping: stop, failed: false,
            ...(stop ? { localHold: true } : {}),
        });
        const sentAt = performance.now();
        try {
            const result = await this.transport.send(event, AbortSignal.any([
                this.lifecycle.signal, AbortSignal.timeout(3500),
            ]));
            if (ticket !== this.generation || this.lifecycle.signal.aborted) return;
            const confirmed = await this.transport.read(AbortSignal.any([
                this.lifecycle.signal, AbortSignal.timeout(1500),
            ]));
            if (ticket !== this.generation || this.lifecycle.signal.aborted) return;
            this.failures = 0;
            const controlFailed = (stop && !confirmed.isStopped) || (resume && confirmed.isStopped);
            const localHold = resume && !controlFailed && result.outcome !== "conflict"
                ? false : this.snapshot.localHold;
            const active = localHold || this.hidden ? null : selectReaction(
                event, result, confirmed, sentAt, performance.now(), Date.now(),
            );
            this.update({ status: "online", state: confirmed, localHold, active,
                last: {
                    event,
                    outcome: result.outcome,
                    idle: idleDiagnostic(event.type, result, active !== null),
                },
                failed: controlFailed || result.outcome === "conflict",
            });
            if (active) {
                this.expiryTimer = setTimeout(() => this.clearReaction(),
                    Math.max(0, active.deadline - performance.now()));
            }
        } catch {
            if (ticket !== this.generation || this.lifecycle.signal.aborted) return;
            this.failures++;
            this.clearReaction();
            this.update({ status: "offline", state: null, failed: true });
        } finally {
            this.pending.delete(type);
            this.update({ pending: this.pending.size > 0, stopping: this.pending.has("control.stop") });
            this.schedule();
        }
    }

    setHidden(hidden: boolean): void {
        this.hidden = hidden;
        if (hidden) {
            this.cancelPoll();
            this.clearReaction();
            ++this.generation;
            this.update({ status: "checking", state: null });
        } else {
            void this.refresh();
        }
    }

    dispose(): void {
        this.lifecycle.abort();
        this.cancelPoll();
        clearTimeout(this.expiryTimer);
    }
}
