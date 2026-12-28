import { maySubmit } from "../../contracts/physicalDevice.ts";
import type { DeviceStatus, PhysicalAction } from "../../contracts/physicalDevice.ts";
import { remember } from "./robotHistory.ts";
import type { Moment } from "./robotHistory.ts";
import { PhysicalUnavailable } from "../../services/physicalDeviceApi.ts";

type Connection = "checking" | "available" | "unavailable" | "disabled";
type Receipt = { action: PhysicalAction; result: "accepted" | "refused" | "unknown"; session: string };
export type PhysicalSnapshot = {
    connection: Connection;
    status: DeviceStatus | null;
    pending: PhysicalAction | null;
    receipt: Receipt | null;
    facesWanted: boolean;
    facesFailed: boolean;
    history: readonly Moment[];
};
export const initialPhysicalSnapshot: PhysicalSnapshot = { connection: "checking", status: null, pending: null, receipt: null, facesWanted: false, facesFailed: false, history: [] };
type Transport = {
    read: (signal: AbortSignal) => Promise<DeviceStatus>;
    send: (action: PhysicalAction, session: string, signal: AbortSignal) => Promise<boolean>;
};

export class PhysicalSession {
    private snapshot = initialPhysicalSnapshot;
    private visible = false;
    private lifetime = 0;
    private actionTicket = 0;
    private timer: ReturnType<typeof setTimeout> | null = null;
    private reading: AbortController | null = null;
    private readonly actions = new Set<AbortController>();
    // Faces wanted in this exact session: activate, enable, give up at the deadline.
    // A refusal means nothing happened, so it may be asked again twice. An unknown result is never repeated.
    private faces: { session: string; until: number; sent: Set<PhysicalAction>; refusals: number } | null = null;

    private readonly transport: Transport;
    private readonly publish: (snapshot: PhysicalSnapshot) => void;

    constructor(transport: Transport, publish: (snapshot: PhysicalSnapshot) => void) {
        this.transport = transport;
        this.publish = publish;
    }

    setVisible(visible: boolean): void {
        if (this.visible === visible) return;
        this.visible = visible;
        this.lifetime++;
        this.cancelRead();
        for (const action of this.actions) action.abort();
        this.actions.clear();
        this.faces = null;
        this.update({ ...initialPhysicalSnapshot, history: this.snapshot.history });
        if (visible) void this.poll();
    }

    dispose(): void { this.setVisible(false); }

    private update(next: PhysicalSnapshot): void {
        this.snapshot = next;
        this.publish(next);
    }

    private cancelRead(): void {
        if (this.timer !== null) clearTimeout(this.timer);
        this.timer = null;
        this.reading?.abort();
        this.reading = null;
    }

    private async poll(): Promise<void> {
        if (!this.visible || this.reading !== null) return;
        const lifetime = this.lifetime;
        const controller = new AbortController();
        this.reading = controller;
        try {
            const status = await this.transport.read(AbortSignal.any([controller.signal, AbortSignal.timeout(3000)]));
            if (!this.visible || lifetime !== this.lifetime || this.reading !== controller) return;
            const receipt = status.connected && this.snapshot.receipt?.session === status.sessionId ? this.snapshot.receipt : null;
            this.update({ ...this.snapshot, connection: "available", status, receipt,
                history: remember(this.snapshot.history, status.robot, Date.now()) });
            this.continueFaces(status);
        } catch (error) {
            if (!this.visible || lifetime !== this.lifetime || this.reading !== controller) return;
            this.update({ ...this.snapshot, connection: error instanceof PhysicalUnavailable && error.disabled ? "disabled" : "unavailable", status: null, receipt: null });
        } finally {
            if (this.visible && lifetime === this.lifetime && this.reading === controller) {
                this.reading = null;
                this.timer = setTimeout(() => { this.timer = null; void this.poll(); }, 900);
            }
        }
    }

    showFaces(show: boolean): void {
        const status = this.snapshot.status;
        this.endFaces(false);
        if (!show) { if (status?.dialogExpressions) void this.submit("dialog-off"); return; }
        if (!status?.connected || !status.sessionId || !status.expressionsSupported || status.dialogExpressions) return;
        this.faces = { session: status.sessionId, until: Date.now() + 12_000, sent: new Set(), refusals: 0 };
        this.update({ ...this.snapshot, facesWanted: true, facesFailed: false });
        this.continueFaces(status);
    }

    // Stop calls this first, so nothing is activated after it.
    cancelFaces(): void { this.endFaces(false); }

    private endFaces(failed: boolean): void {
        const wanted = this.faces !== null;
        this.faces = null;
        if (wanted || this.snapshot.facesFailed) this.update({ ...this.snapshot, facesWanted: false, facesFailed: failed });
    }

    private continueFaces(status: DeviceStatus): void {
        const { faces } = this;
        if (!faces) return;
        if (status.dialogExpressions) { this.endFaces(false); return; }
        if (status.sessionId !== faces.session || Date.now() > faces.until) { this.endFaces(true); return; }
        const next = !status.armed && !faces.sent.has("arm") ? "arm" : "dialog-on";
        if (faces.sent.has(next) || !maySubmit(status, this.snapshot.pending, next)) return;
        faces.sent.add(next);
        void this.submit(next).then((result) => {
            if (this.faces !== faces || result === "accepted") return;
            if (result === "refused" && ++faces.refusals < 3) faces.sent.delete(next);
            else this.endFaces(true);
        });
    }

    async submit(action: PhysicalAction): Promise<Receipt["result"]> {
        if (action === "stop") this.cancelFaces();
        const status = this.snapshot.status;
        if (!this.visible || !maySubmit(status, this.snapshot.pending, action) || !status?.sessionId) return "unknown";
        const session = status.sessionId;
        const lifetime = this.lifetime;
        const ticket = ++this.actionTicket;
        const controller = new AbortController();
        this.actions.add(controller);
        this.update({ ...this.snapshot, pending: action, receipt: null });
        let result: Receipt["result"] = "unknown";
        try {
            result = await this.transport.send(action, session, AbortSignal.any([controller.signal, AbortSignal.timeout(5500)])) ? "accepted" : "refused";
        } catch { /* An unknown result is never retried automatically. */ }
        finally { this.actions.delete(controller); }
        if (!this.visible || lifetime !== this.lifetime || ticket !== this.actionTicket) return "unknown";
        // Do not reopen controls using a status sampled before the operation.
        const sameSession = this.snapshot.status?.connected && this.snapshot.status.sessionId === session;
        this.cancelRead();
        this.update({ ...this.snapshot, status: null, connection: "checking", pending: null,
            receipt: sameSession ? { action, result, session } : null });
        void this.poll();
        return result;
    }
}
