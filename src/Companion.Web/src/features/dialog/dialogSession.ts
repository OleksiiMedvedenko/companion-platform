import { isDialogResponse, validText } from "../../contracts/dialog.ts";
import type { DialogRequest, DialogResponse, DialogSettings } from "../../contracts/dialog.ts";
import type { Locale } from "../../localization/messages.ts";
import type { PetState } from "../../contracts/petState.ts";

export type Turn = { request: DialogRequest; result: DialogResponse };
export type DialogSnapshot = {
    turns: Turn[];
    lastReliableLocale: Locale | null;
    pending: boolean;
    notice: "idle" | "cancelled" | "failed" | "suppressed" | "busy";
};
export const DIALOG_TIMEOUT_MS = 35_000;

export const initialDialog: DialogSnapshot = {
    turns: [], lastReliableLocale: null, pending: false, notice: "idle",
};
export type DialogTransport = {
    send: (request: DialogRequest, signal: AbortSignal) => Promise<DialogResponse>;
    read: (signal: AbortSignal) => Promise<PetState>;
};

export function dialogGeneration(state: PetState | null): number | null {
    return state && !state.isMuted && !state.isStopped ? state.outputGeneration : null;
}

export class DialogSession {
    private snapshot = initialDialog;
    private active: AbortController | null = null;
    private generation: number | null = null;
    private disposed = false;
    private transport: DialogTransport;
    private publish: (snapshot: DialogSnapshot) => void;
    private id: () => string;

    constructor(transport: DialogTransport, publish: (snapshot: DialogSnapshot) => void,
        id = () => crypto.randomUUID()) {
        this.transport = transport;
        this.publish = publish;
        this.id = id;
    }

    private update(patch: Partial<DialogSnapshot>): void {
        if (this.disposed) return;
        this.snapshot = { ...this.snapshot, ...patch };
        this.publish(this.snapshot);
    }

    setPermission(generation: number | null): void {
        if (generation !== this.generation) this.cancel();
        this.generation = generation;
    }

    cancel(): void {
        if (!this.active) return;
        this.active.abort();
        this.active = null;
        this.update({ pending: false, notice: "cancelled" });
    }

    clear(): void {
        this.cancel();
        this.update(initialDialog);
    }

    async send(text: string, settings: DialogSettings, onReply?: (reply: DialogResponse) => void): Promise<boolean> {
        const generation = this.generation;
        if (this.disposed || this.active || generation === null || !validText(text)) return false;
        const request: DialogRequest = {
            v: 1, correlationId: this.id(), text: text.trim(), mode: settings.mode,
            tutorLocale: settings.tutorLocale, allowHumor: settings.allowHumor,
            lastReliableLocale: this.snapshot.lastReliableLocale,
        };
        if (settings.useContext) {
            const history = this.snapshot.turns.filter(({ result }) => result.outcome === "completed")
                .slice(-3).map(({ request: prior, result }) => ({
                    user: prior.text.slice(0, 400), assistant: (result.text ?? "").slice(0, 400),
                })).filter((turn) => turn.user.trim() && turn.assistant.trim());
            // Keep the existing HTTP body limit, including multibyte text.
            request.history = history;
            while (history.length && new TextEncoder().encode(JSON.stringify(request)).length > 3800) history.shift();
        }
        const controller = new AbortController();
        this.active = controller;
        this.update({ pending: true, notice: "idle" });
        const signal = AbortSignal.any([controller.signal, AbortSignal.timeout(DIALOG_TIMEOUT_MS)]);
        try {
            const result = await this.transport.send(request, signal);
            if (this.active !== controller) return false;
            if (!isDialogResponse(result, request) || signal.aborted) throw new Error("Invalid or expired reply.");
            if (result.outcome === "suppressed" || result.outcome === "busy") {
                this.update({ notice: result.outcome });
                return false;
            }
            const confirmed = await this.transport.read(signal);
            if (this.active !== controller) return false;
            if (signal.aborted) throw new Error("Expired reply.");
            if (dialogGeneration(confirmed) !== generation || this.generation !== generation) {
                this.update({ notice: "suppressed" });
                return false;
            }
            this.update({
                turns: [...this.snapshot.turns, { request, result }].slice(-30),
                lastReliableLocale: result.language.lastReliableLocale,
            });
            if (result.outcome === "completed") onReply?.(result);
            return true;
        } catch {
            if (this.active === controller) this.update({ notice: "failed" });
            return false;
        } finally {
            if (this.active === controller) {
                this.active = null;
                this.update({ pending: false });
            }
        }
    }

    dispose(): void {
        this.disposed = true;
        this.active?.abort();
        this.active = null;
    }
}
