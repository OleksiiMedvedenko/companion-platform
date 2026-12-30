import type { Receipt } from "../../contracts/capabilities.ts";

export type Frame = { number: number; picture: Blob };
export type ViewState = "off" | "starting" | "on" | "failed";
export type ViewSnapshot = { state: ViewState; url: string | null; reason: string | null };
export type ViewTransport = {
    start: (session: string) => Promise<Receipt>;
    stop: (session: string) => Promise<unknown>;
    // null: no newer picture yet. "off": the Host has no view.
    next: (session: string, after: number, signal: AbortSignal) => Promise<Frame | null | "off">;
};
type Images = { create: (picture: Blob) => string; revoke: (url: string) => void };
type Sleep = (milliseconds: number) => Promise<void>;

export const viewOff: ViewSnapshot = { state: "off", url: null, reason: null };
const attempts = 5;

// Shows one picture after another while somebody looks. The Host ends the view by itself when reading stops.
export class LiveView {
    private readonly transport: ViewTransport;
    private readonly publish: (snapshot: ViewSnapshot) => void;
    private readonly images: Images;
    private readonly sleep: Sleep;
    private running: AbortController | null = null;
    private session = "";
    private url: string | null = null;

    constructor(transport: ViewTransport, publish: (snapshot: ViewSnapshot) => void, images: Images, sleep: Sleep) {
        this.transport = transport; this.publish = publish; this.images = images; this.sleep = sleep;
    }

    async start(session: string): Promise<void> {
        this.stop();
        const run = new AbortController();
        this.running = run; this.session = session;
        this.show("starting");
        let reason: string | null = "notReady";
        for (let attempt = 0; attempt < attempts; attempt++) {
            try { reason = (await this.transport.start(session)).reason; } catch { reason = "unavailable"; }
            if (run.signal.aborted) {
                // Stopped while the request was on its way.
                if (reason === null && this.running === null) void this.transport.stop(session).catch(() => undefined);
                return;
            }
            if (reason === null || !["notReady", "busy", "pending", "uncertain", "unavailable"].includes(reason)) break;
            await this.sleep(400);
            if (run.signal.aborted) return;
        }
        if (reason !== null) { this.end(reason); return; }
        await this.follow(session, run.signal);
    }

    stop(): void {
        if (!this.running) { this.end(null); return; }
        this.running.abort();
        this.end(null);
        void this.transport.stop(this.session).catch(() => undefined);
    }

    private async follow(session: string, signal: AbortSignal): Promise<void> {
        let after = 0, misses = 0;
        while (!signal.aborted) {
            let frame: Frame | null | "off";
            try { frame = await this.transport.next(session, after, signal); misses = 0; }
            catch {
                if (signal.aborted) return;
                if (++misses >= attempts) { this.end("unavailable"); return; }
                await this.sleep(400);
                continue;
            }
            if (signal.aborted) return;
            if (frame === "off") { this.end("ended"); return; }
            if (!frame) continue;
            after = frame.number;
            const old = this.url;
            this.url = this.images.create(frame.picture);
            this.publish({ state: "on", url: this.url, reason: null });
            if (old) this.images.revoke(old);
        }
    }

    private show(state: ViewState, reason: string | null = null): void { this.publish({ state, url: this.url, reason }); }

    private end(reason: string | null): void {
        this.running = null;
        const old = this.url;
        this.url = null;
        this.show(reason === null ? "off" : "failed", reason);
        if (old) this.images.revoke(old);
    }
}
