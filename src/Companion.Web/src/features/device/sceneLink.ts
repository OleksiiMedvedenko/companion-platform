import type { DeviceStatus, SceneAction } from "../../contracts/physicalDevice.ts";
import type { Look } from "../hub/look.ts";

type Send = (action: SceneAction, session: string) => Promise<boolean>;
// The robot closes its mouth by itself 4 s after the last repeat.
export const talkRepeat = 1500;
// Between two parts of a reply the voice is silent for a moment. The mouth waits for the next one.
export const talkPause = 500;

// Tells the robot how the face looks and when the PC speaks. One request at a time, only the newest look waits.
export class SceneLink {
    private session: string | null = null;
    private faces = false;
    private look: SceneAction | null = null;
    private worn: string | null = null;
    private speaking = false;
    private told = false;
    private busy = false;
    private timer: ReturnType<typeof setTimeout> | null = null;
    private readonly send: Send;

    constructor(send: Send) { this.send = send; }

    // null means "not known at this moment" and changes nothing.
    follow(status: DeviceStatus | null): void {
        if (!status) return;
        const session = status.connected && status.sceneSupported ? status.sessionId : null;
        if (session !== this.session) { this.worn = null; this.told = false; }
        this.session = session;
        this.faces = status.dialogExpressions;
        this.next();
    }

    wear({ style, color }: Look): void {
        this.look = `look/${style}/${color.slice(1).toUpperCase()}`;
        this.next();
    }

    voice(speaking: boolean): void {
        if (speaking) {
            this.speaking = true;
            this.plan(0);
        } else if (this.speaking) {
            this.speaking = false;
            this.plan(talkPause);
        }
    }

    dispose(): void {
        if (this.timer !== null) clearTimeout(this.timer);
        this.timer = null;
        this.speaking = false;
        if (this.told && this.session) void this.send("talk-off", this.session).catch(() => false);
        this.told = false;
        this.session = null;
    }

    private plan(delay: number): void {
        if (this.timer !== null) clearTimeout(this.timer);
        this.timer = setTimeout(() => { this.timer = null; void this.talk(); }, delay);
    }

    private async talk(): Promise<void> {
        const { session, speaking } = this;
        if (speaking) this.plan(talkRepeat);
        if (!session || (speaking ? !this.faces : !this.told)) return;
        if (this.busy) { this.plan(50); return; }
        this.told = speaking;
        await this.post(speaking ? "talk-on" : "talk-off", session);
    }

    private next(): void {
        const { session, look } = this;
        if (!session || !look || this.busy || this.worn === look) return;
        // A refused look is offered again with the next status, about once a second.
        void this.post(look, session).then((accepted) => {
            if (!accepted || session !== this.session) return;
            this.worn = look;
            this.next();
        });
    }

    private async post(action: SceneAction, session: string): Promise<boolean> {
        this.busy = true;
        try { return await this.send(action, session); }
        catch { return false; }
        finally { this.busy = false; }
    }
}
