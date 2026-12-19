import { maySubmit } from "../../contracts/physicalDevice.ts";
import type { DeviceStatus, PhysicalAction } from "../../contracts/physicalDevice.ts";
import { PhysicalUnavailable } from "../../services/physicalDeviceApi.ts";

type Connection = "checking" | "available" | "unavailable" | "disabled";
type Receipt = { action: PhysicalAction; result: "accepted" | "refused" | "unknown"; session: string };
export type PhysicalSnapshot = {
    connection: Connection;
    status: DeviceStatus | null;
    pending: PhysicalAction | null;
    receipt: Receipt | null;
};
export const initialPhysicalSnapshot: PhysicalSnapshot = { connection: "checking", status: null, pending: null, receipt: null };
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
        this.update(initialPhysicalSnapshot);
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
            this.update({ ...this.snapshot, connection: "available", status, receipt });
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

    async submit(action: PhysicalAction): Promise<void> {
        const status = this.snapshot.status;
        if (!this.visible || !maySubmit(status, this.snapshot.pending, action) || !status?.sessionId) return;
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
        if (!this.visible || lifetime !== this.lifetime || ticket !== this.actionTicket) return;
        // Do not reopen controls using a status sampled before the operation.
        const sameSession = this.snapshot.status?.connected && this.snapshot.status.sessionId === session;
        this.cancelRead();
        this.update({ ...this.snapshot, status: null, connection: "checking", pending: null,
            receipt: sameSession ? { action, result, session } : null });
        void this.poll();
    }
}
