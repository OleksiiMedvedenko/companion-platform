import type { CapabilityRequest, CapabilityState, CapabilityStatus, HeadMove, Receipt, TestedCapability } from "../../contracts/capabilities.ts";
import { PhysicalUnavailable } from "../../services/physicalDeviceApi.ts";

export const testIds = ["connection", "touch", "photo", "head", "stop"] as const;
// "alive" is a switch, not a test: it stays on afterwards and is not part of "Check everything".
// Enough for an ordinary day. The photo and the head moves by command are checked only when needed.
export const dailyIds = ["connection", "touch", "stop"] as const;
export type TestId = (typeof testIds)[number] | "alive";
export type StepId = "find" | "steady" | "wake" | "clean" | "repair" | "touchOn" | "touch" |
    "cameraOn" | "cameraReady" | "capture" | "off" | "look" | "stop" | "verify" |
    "headOn" | HeadMove | "aliveOn" | "aliveOff";
export type Problem = "offline" | "disabled" | "disconnected" | "unsupported" | "notReady" | "busy" | "noAnswer" |
    "stoppedElsewhere" | "sessionLimit" | "noTouch" | "cameraNotReady" | "cameraFault" | "photoFailed" | "photoSlow" |
    "notOff" | "notStopped" | "cameraUnsure" | "needsRestart" |
    "headFault" | "muted";
export type Step = { id: StepId; state: "waiting" | "active" | "done" | "failed" };
export type Facts = { zone?: number; heldMs?: number; alive?: boolean };
export type TestResult = { outcome: "passed"; facts: Facts } | { outcome: "stopped" } | { outcome: "failed"; problem: Problem };
// Seconds count down while waiting for a touch and up while waiting for a photo.
export type TestCard = { steps: Step[]; seconds: number | null; result: TestResult | null };
export type Link = "checking" | "offline" | "disabled" | "ready";
export type StopState = "idle" | "sending" | "stopped" | "nothing" | "unconfirmed" | "cameraUnsure";
export type PhotoEnd = "expired" | "stopped" | "removed";
export type TestsSnapshot = {
    link: Link;
    status: CapabilityStatus | null;
    // Which robot the results below belong to. Known only from the Host.
    simulated: boolean | null;
    running: TestId | null;
    all: boolean;
    cards: Record<TestId, TestCard>;
    photo: { url: string; secondsLeft: number } | null;
    photoEnd: PhotoEnd | null;
    stop: StopState;
};

export type TestsTransport = {
    read: (signal?: AbortSignal) => Promise<CapabilityStatus>;
    arm: (session: string) => Promise<boolean>;
    stop: (session: string) => Promise<boolean>;
    leave: (session: string) => void;
    request: (action: CapabilityRequest, session: string) => Promise<Receipt>;
    photo: (session: string, id: string, signal: AbortSignal) => Promise<Blob>;
};
export type Clock = { now: () => number; sleep: (milliseconds: number, signal: AbortSignal) => Promise<void> };
export type Images = { create: (photo: Blob) => string; revoke: (url: string) => void };

export const limits = {
    poll: 1000, step: 250, steady: 2500, wake: 4000, settle: 5000, enable: 5000, touch: 30000,
    camera: 6000, photo: 16000, off: 4000, stop: 4000, look: 6000, move: 9000,
};

const plans: Record<TestId, StepId[]> = {
    connection: ["find", "steady"],
    touch: ["wake", "touchOn", "touch", "off"],
    photo: ["wake", "cameraOn", "cameraReady", "capture", "off"],
    head: ["wake", "headOn", "left", "right", "nod", "shake", "center", "off"],
    stop: ["wake", "touchOn", "stop", "verify"],
    alive: ["wake", "aliveOn"],
};
const needs: Partial<Record<TestId, TestedCapability>> = { touch: "headTouch", photo: "camera", head: "motion", alive: "idleMotion" };

const emptyCard: TestCard = { steps: [], seconds: null, result: null };
const emptyCards = (): Record<TestId, TestCard> =>
    ({ connection: emptyCard, touch: emptyCard, photo: emptyCard, head: emptyCard, stop: emptyCard, alive: emptyCard });
export const initialTests: TestsSnapshot = {
    link: "checking", status: null, simulated: null, running: null, all: false, cards: emptyCards(), photo: null, photoEnd: null, stop: "idle",
};

export const browserClock: Clock = {
    now: () => Date.now(),
    sleep: (milliseconds, signal) => new Promise((resolve, reject) => {
        if (signal.aborted) { reject(signal.reason); return; }
        const abort = () => { clearTimeout(timer); reject(signal.reason); };
        const timer = setTimeout(() => { signal.removeEventListener("abort", abort); resolve(); }, milliseconds);
        signal.addEventListener("abort", abort, { once: true });
    }),
};

class Failure extends Error {
    readonly problem: Problem;
    constructor(problem: Problem) { super(problem); this.problem = problem; }
}

type Run = { signal: AbortSignal; id: TestId; session: string; armed: boolean; enabled: TestedCapability | null };

export function capabilityOf(status: CapabilityStatus, name: string): CapabilityState | undefined {
    return status.capabilities.find((item) => item.name === name);
}

function isSupported(status: CapabilityStatus, name: TestedCapability): boolean {
    const item = capabilityOf(status, name);
    return status.supported && item?.advertised === true && item.implemented;
}

// The robot confirmed Stop, nothing is allowed and no photo is kept.
function isStopped(status: CapabilityStatus): boolean {
    return status.stop === "confirmed" && !status.armed && status.camera.snapshotId === null &&
        status.capabilities.every((item) => item.state === "off" || item.state === "fault");
}

export function isAlive(status: CapabilityStatus | null): boolean {
    return status !== null && capabilityOf(status, "idleMotion")?.state === "on";
}

// After a camera fault the sensor may still be running, whatever else is off.
export function isCameraUnsure(status: CapabilityStatus): boolean {
    return capabilityOf(status, "camera")?.state === "fault";
}

// Why a test cannot be started now, or null. The connection test always can.
export function blocker(snapshot: TestsSnapshot, id: TestId): Problem | null {
    if (id === "connection") return null;
    if (snapshot.link === "disabled") return "disabled";
    if (snapshot.link !== "ready" || !snapshot.status) return "offline";
    if (!snapshot.status.connected) return "disconnected";
    const capability = needs[id];
    if (capability && !isSupported(snapshot.status, capability)) return "unsupported";
    return id === "photo" && ["starting", "on"].includes(snapshot.status.camera.view) ? "busy" : null;
}

function refusal(reason: string | null): Problem {
    switch (reason) {
        case "sessionChanged": case "notConnected": return "disconnected";
        case "notAdvertised": case "notImplemented": case "notSupported": case "unsupported": return "unsupported";
        case "busy": case "pending": case "uncertain": return "busy";
        case "disarmed": case "stop": case "off": case "disabled": case "generation": case "revoked": return "stoppedElsewhere";
        case "faulted": case "hardware": return "cameraFault";
        case "mediaUnavailable": return "cameraNotReady";
        case "sessionLimit": return "sessionLimit";
        case "muted": return "muted";
        default: return "notReady";
    }
}

// The answer to one exact request. Older or foreign results are ignored.
function answered(item: CapabilityState | undefined, id: string): boolean {
    const last = item?.lastResult;
    if (!last || last.id !== id || last.result === "pending" || last.result === "running") return false;
    switch (last.result) {
        case "applied": case "completed": return true;
        case "noAck": case "duplicate": case "expired": throw new Failure("noAnswer");
        case "failed": throw new Failure(last.reason === "hardware" || item?.fault ? "cameraFault" : last.reason === "noEnd" ? "photoSlow" : "photoFailed");
        default: throw new Failure(refusal(last.reason));
    }
}

// Runs one test at a time, only after an explicit press. Nothing here starts,
// repeats or resumes an action by itself; Stop is the only request sent twice.
export class RobotTests {
    private snapshot = initialTests;
    private active = false;
    private work: AbortController | null = null;
    private watching: AbortController | null = null;
    private photoLife: AbortController | null = null;
    private photo: { id: string; url: string; expiresAt: number } | null = null;
    private session: string | null = null;
    private sending: Promise<unknown> = Promise.resolve();
    private stopTicket = 0;

    private readonly transport: TestsTransport;
    private readonly publish: (snapshot: TestsSnapshot) => void;
    private readonly clock: Clock;
    private readonly images: Images;

    constructor(transport: TestsTransport, publish: (snapshot: TestsSnapshot) => void, clock: Clock, images: Images) {
        this.transport = transport;
        this.publish = publish;
        this.clock = clock;
        this.images = images;
    }

    start(): void {
        if (this.active) return;
        this.active = true;
        void this.watch();
    }

    dispose(): void {
        if (!this.active) return;
        const unfinished = this.work !== null || this.snapshot.stop === "sending";
        this.stopTicket++;
        this.halt();
        this.dropPhoto(null);
        if (unfinished && this.session) this.transport.leave(this.session);
        this.session = null;
        this.update({ ...initialTests, cards: emptyCards() });
        this.active = false;
    }

    async run(id: TestId): Promise<void> {
        if (!this.active || this.work || this.snapshot.stop === "sending" || blocker(this.snapshot, id)) return;
        await this.perform([id], false);
    }

    async runAll(ids: readonly (typeof testIds)[number][] = testIds): Promise<void> {
        const { status, link } = this.snapshot;
        if (!this.active || this.work || this.snapshot.stop === "sending" || link !== "ready" || !status?.connected) return;
        // On the real robot only the everyday checks run in a row: no camera and no commanded moves.
        if (!status.simulated && ids.some((id) => !dailyIds.some((daily) => daily === id))) return;
        this.update({ cards: emptyCards() });
        await this.perform([...ids], true);
    }

    // Never waits for a running test: cancels it, drops the photo and sends at once.
    async stop(): Promise<void> {
        if (!this.active) return;
        const ticket = ++this.stopTicket;
        const { running, cards } = this.snapshot;
        this.halt();
        this.dropPhoto("stopped");
        if (running) this.card(running, {
            seconds: null, result: { outcome: "stopped" },
            steps: cards[running].steps.map((step) => step.state === "active" ? { id: step.id, state: "waiting" } : step),
        });
        this.update({ stop: "sending", running: null, all: false });
        const controller = new AbortController();
        this.watching = controller;
        let result: StopState = "unconfirmed";
        try {
            let session = this.session;
            if (!session) {
                try { session = (await this.observe(controller.signal)).sessionId; }
                catch { controller.signal.throwIfAborted(); }
            }
            for (let attempt = 0; attempt < 2 && result === "unconfirmed"; attempt++) {
                if (session) await this.transport.stop(session).catch(() => false);
                // A request sent just before Stop may land after it.
                await this.sending;
                const until = this.clock.now() + limits.stop;
                while (result === "unconfirmed" && this.clock.now() < until) {
                    controller.signal.throwIfAborted();
                    try {
                        const status = await this.observe(controller.signal);
                        if (!status.connected) result = "nothing";
                        else if (isStopped(status)) result = isCameraUnsure(status) ? "cameraUnsure" : "stopped";
                        // Stop disarms at once, so armed means that a late request landed after it.
                        else if (status.armed || status.sessionId !== session) { session = status.sessionId; break; }
                    } catch { controller.signal.throwIfAborted(); }
                    if (result === "unconfirmed") await this.clock.sleep(limits.step, controller.signal);
                }
            }
        } catch { /* A newer Stop or leaving the page took over. */ }
        if (!this.active || ticket !== this.stopTicket) return;
        this.update({ stop: result });
        void this.watch();
    }

    private update(change: Partial<TestsSnapshot>): void {
        if (!this.active) return;
        const photo = this.photo && { url: this.photo.url, secondsLeft: Math.max(0, Math.ceil((this.photo.expiresAt - this.clock.now()) / 1000)) };
        this.snapshot = { ...this.snapshot, ...change, photo };
        this.publish(this.snapshot);
    }

    private card(id: TestId, change: Partial<TestCard>): void {
        this.update({ cards: { ...this.snapshot.cards, [id]: { ...this.snapshot.cards[id], ...change } } });
    }

    private halt(): void {
        this.work?.abort();
        this.work = null;
        this.watching?.abort();
        this.watching = null;
    }

    private dropPhoto(end: PhotoEnd | null): void {
        this.photoLife?.abort();
        this.photoLife = null;
        if (!this.photo) return;
        this.images.revoke(this.photo.url);
        this.photo = null;
        this.update({ photoEnd: end });
    }

    private keepPhoto(id: string, photo: Blob, seconds: number): void {
        this.dropPhoto(null);
        const life = new AbortController();
        this.photoLife = life;
        this.photo = { id, url: this.images.create(photo), expiresAt: this.clock.now() + seconds * 1000 };
        this.update({ photoEnd: null });
        this.clock.sleep(seconds * 1000, life.signal).then(() => this.dropPhoto("expired"), () => undefined);
    }

    private async watch(): Promise<void> {
        const controller = new AbortController();
        this.watching = controller;
        while (!controller.signal.aborted) {
            try { await this.observe(controller.signal); } catch { /* Shown as the link state. */ }
            try { await this.clock.sleep(limits.poll, controller.signal); } catch { return; }
        }
    }

    private async observe(signal: AbortSignal): Promise<CapabilityStatus> {
        let status: CapabilityStatus;
        try { status = await this.transport.read(signal); }
        catch (error) {
            signal.throwIfAborted();
            const link = error instanceof PhysicalUnavailable && error.disabled ? "disabled" : "offline";
            this.dropPhoto("removed");
            this.update({ link, status: null });
            throw new Failure(link);
        }
        signal.throwIfAborted();
        if (this.photo && (status.sessionId !== this.session || status.camera.snapshotId !== this.photo.id))
            this.dropPhoto(status.sessionId === this.session && this.photo.expiresAt - this.clock.now() < 2000 ? "expired" : "removed");
        this.session = status.sessionId;
        const other = this.snapshot.simulated !== null && this.snapshot.simulated !== status.simulated;
        this.update({ link: "ready", status, simulated: status.simulated, ...(other ? { cards: emptyCards(), photoEnd: null } : {}) });
        return status;
    }

    private async perform(ids: TestId[], all: boolean): Promise<void> {
        const controller = new AbortController();
        this.watching?.abort();
        this.work = controller;
        this.update({ stop: "idle", all });
        for (const id of ids) {
            const next = await this.execute(id, controller.signal, all);
            if (controller.signal.aborted) return;
            if (!next) break;
        }
        this.work = null;
        this.update({ running: null, all: false });
        void this.watch();
    }

    // False when the remaining tests make no sense any more.
    private async execute(id: TestId, signal: AbortSignal, all: boolean): Promise<boolean> {
        const run: Run = { signal, id, session: "", armed: false, enabled: null };
        const plan = id === "stop" && all && this.photo ? ["look" as const, ...plans[id]]
            : id === "alive" && isAlive(this.snapshot.status) ? ["aliveOff" as const] : plans[id];
        this.update({ running: id, ...(id === "photo" ? { photoEnd: null } : {}) });
        this.card(id, { steps: plan.map((step) => ({ id: step, state: "waiting" })), seconds: null, result: null });
        let result: TestResult;
        try { result = { outcome: "passed", facts: await this.body(run) }; }
        catch (error) { result = this.failed(run, error); }
        const lost = result.outcome === "failed" && ["disconnected", "offline", "disabled"].includes(result.problem);
        if (run.enabled && !lost && !signal.aborted) {
            try { await this.step(run, "off", () => this.turnOff(run)); }
            catch (error) {
                const problem = this.failed(run, error);
                if (result.outcome === "passed") result = problem;
                if (problem.outcome === "failed" && problem.problem === "notOff")
                    await this.post(run, () => this.transport.stop(run.session)).catch(() => false);
            }
        }
        // Stop or leaving the page has already closed this card.
        if (signal.aborted) return false;
        this.card(id, { seconds: null, result });
        return !lost;
    }

    private failed(run: Run, error: unknown): TestResult {
        if (run.signal.aborted) return { outcome: "stopped" };
        const found = error instanceof Failure ? error.problem : "noAnswer";
        const head = run.id === "head" || run.id === "alive";
        const problem = head && ["cameraFault", "photoFailed", "photoSlow"].includes(found) ? "headFault" : found;
        // The robot keeps a failed start until reboot, so repeating cannot help.
        const locked = (problem === "cameraFault" || problem === "headFault") && this.snapshot.status &&
            capabilityOf(this.snapshot.status, needs[run.id] ?? "camera")?.fault === "initFailed";
        return { outcome: "failed", problem: locked ? "needsRestart" : problem };
    }

    private async body(run: Run): Promise<Facts> {
        switch (run.id) {
            case "connection": return this.testConnection(run);
            case "touch": return this.testTouch(run);
            case "photo": return this.testPhoto(run);
            case "head": return this.testHead(run);
            case "stop": return this.testStop(run);
            case "alive": return this.switchAlive(run);
        }
    }

    private async testConnection(run: Run): Promise<Facts> {
        await this.step(run, "find", () => this.connect(run));
        await this.step(run, "steady", async () => {
            const until = this.clock.now() + limits.steady;
            await this.until(run, () => this.clock.now() >= until, limits.steady * 2, "disconnected");
        });
        return {};
    }

    private async testTouch(run: Run): Promise<Facts> {
        await this.step(run, "wake", () => this.wake(run));
        const { headTouch: { count } } = await this.turnOn(run, "headTouch", "touchOn");
        const { headTouch } = await this.step(run, "touch", () => this.until(run, (status) => {
            if (status.headTouch.count > count) return true;
            if (capabilityOf(status, "headTouch")?.state !== "on") throw new Failure("stoppedElsewhere");
            return false;
        }, limits.touch, "noTouch", "down"));
        return { zone: headTouch.lastZone ?? undefined, heldMs: headTouch.lastHeldMs ?? undefined };
    }

    private async testPhoto(run: Run): Promise<Facts> {
        await this.step(run, "wake", () => this.wake(run));
        await this.turnOn(run, "camera", "cameraOn");
        await this.step(run, "cameraReady", () => this.until(run, (status) => {
            if (capabilityOf(status, "camera")?.state !== "on") throw new Failure("cameraNotReady");
            return status.camera.mediaConnected;
        }, limits.camera, "cameraNotReady"));
        await this.step(run, "capture", async () => {
            this.dropPhoto(null);
            const id = await this.request(run, "camera/capture");
            const { camera } = await this.until(run, (status) => answered(capabilityOf(status, "camera"), id), limits.photo, "photoSlow", "up");
            if (camera.snapshotId !== id || camera.snapshotSecondsLeft === null) throw new Failure("photoFailed");
            let photo: Blob;
            try { photo = await this.transport.photo(run.session, id, run.signal); }
            catch { throw new Failure("photoFailed"); }
            run.signal.throwIfAborted();
            this.keepPhoto(id, photo, camera.snapshotSecondsLeft);
        });
        return {};
    }

    private async testHead(run: Run): Promise<Facts> {
        await this.step(run, "wake", () => this.wake(run));
        await this.turnOn(run, "motion", "headOn");
        for (const move of ["left", "right", "nod", "shake", "center"] as const) {
            await this.step(run, move, async () => {
                const id = await this.request(run, `motion/${move}`);
                await this.until(run, (status) => answered(capabilityOf(status, "motion"), id), limits.move, "headFault");
            });
        }
        return {};
    }

    private async switchAlive(run: Run): Promise<Facts> {
        if (this.snapshot.cards.alive.steps[0]?.id === "aliveOff") {
            await this.connect(run);
            run.enabled = "idleMotion";
            await this.step(run, "aliveOff", () => this.turnOff(run));
            return { alive: false };
        }
        await this.step(run, "wake", () => this.wake(run));
        await this.turnOn(run, "idleMotion", "aliveOn");
        run.enabled = null;
        return { alive: true };
    }

    private async testStop(run: Run): Promise<Facts> {
        if (this.snapshot.cards.stop.steps[0]?.id === "look")
            await this.step(run, "look", () => this.clock.sleep(limits.look, run.signal));
        const status = await this.step(run, "wake", () => this.wake(run));
        if (isSupported(status, "headTouch")) await this.turnOn(run, "headTouch", "touchOn");
        else this.card(run.id, { steps: this.snapshot.cards.stop.steps.filter((step) => step.id !== "touchOn") });
        run.armed = false;
        await this.step(run, "stop", async () => {
            if (!await this.post(run, () => this.transport.stop(run.session))) throw new Failure("notStopped");
        });
        this.dropPhoto("stopped");
        await this.step(run, "verify", () => this.until(run, (status) => {
            if (!isStopped(status)) return false;
            if (isCameraUnsure(status)) throw new Failure("cameraUnsure");
            return true;
        }, limits.stop, "notStopped"));
        run.enabled = null;
        return {};
    }

    private async step<T>(run: Run, id: StepId, action: () => Promise<T>): Promise<T> {
        const mark = (state: Step["state"]) => {
            if (run.signal.aborted) return;
            this.card(run.id, { seconds: null, steps: this.snapshot.cards[run.id].steps.map((step) => step.id === id ? { id, state } : step) });
        };
        mark("active");
        try {
            const value = await action();
            run.signal.throwIfAborted();
            mark("done");
            return value;
        } catch (error) { mark("failed"); throw error; }
    }

    private async connect(run: Run): Promise<CapabilityStatus> {
        const status = await this.observe(run.signal);
        if (!status.connected || !status.sessionId) throw new Failure("disconnected");
        const capability = needs[run.id];
        if (capability && !isSupported(status, capability)) throw new Failure("unsupported");
        run.session = status.sessionId;
        return status;
    }

    private async wake(run: Run): Promise<CapabilityStatus> {
        let status = await this.connect(run);
        if (!status.armed) {
            // Until the robot confirms the last Stop, the Host refuses to start again.
            if (status.stop === "pending") await this.until(run, (next) => next.stop !== "pending", limits.stop, "notStopped");
            if (!await this.post(run, () => this.transport.arm(run.session))) throw new Failure("notReady");
            status = await this.until(run, (next) => next.armed, limits.wake, "notReady");
        }
        run.armed = true;
        return status;
    }

    private async turnOn(run: Run, name: TestedCapability, step: StepId): Promise<CapabilityStatus> {
        const settled = await this.until(run, (status) => {
            const state = capabilityOf(status, name)?.state;
            return state !== "pending" && state !== "uncertain";
        }, limits.settle, "busy");
        const before = capabilityOf(settled, name)?.state;
        if (before === "on" || before === "fault") {
            const extra = before === "on" ? "clean" : "repair";
            const steps = this.snapshot.cards[run.id].steps.flatMap((item): Step[] =>
                item.id === step ? [{ id: extra, state: "waiting" }, item] : [item]);
            this.card(run.id, { steps });
            await this.step(run, extra, async () => {
                const id = await this.request(run, `capability/${name}/${before === "on" ? "disable" : "recover"}`);
                await this.until(run, (status) => {
                    const item = capabilityOf(status, name);
                    // After a timeout the camera may still finish. Any other fault that cannot be cleared needs a reboot.
                    if (before === "fault" && item?.lastResult?.id === id && item.lastResult.result === "rejected" &&
                        item.lastResult.reason === "busy" && item.fault !== "timeout") throw new Failure("needsRestart");
                    return answered(item, id) && item?.state === "off";
                }, limits.settle, "noAnswer");
            });
        }
        return this.step(run, step, async () => {
            run.enabled = name;
            const id = await this.request(run, `capability/${name}/enable`);
            return this.until(run, (status) => answered(capabilityOf(status, name), id) &&
                capabilityOf(status, name)?.state === "on", limits.enable, "noAnswer");
        });
    }

    private async turnOff(run: Run): Promise<void> {
        const name = run.enabled;
        if (!name) return;
        run.armed = false;
        const state = capabilityOf(await this.observe(run.signal), name)?.state;
        if (state === "on" || state === "pending")
            await this.post(run, () => this.transport.request(`capability/${name}/disable`, run.session));
        await this.until(run, (status) => {
            const now = capabilityOf(status, name)?.state;
            if (name === "camera" && isCameraUnsure(status)) throw new Failure("cameraUnsure");
            return now === "off" || now === "fault";
        }, limits.off, "notOff");
        run.enabled = null;
    }

    private async request(run: Run, action: CapabilityRequest): Promise<string> {
        const receipt = await this.post(run, () => this.transport.request(action, run.session));
        if (!receipt.accepted || !receipt.requestId) throw new Failure(refusal(receipt.reason));
        return receipt.requestId;
    }

    // Sent once. Stop waits for the answer, because an aborted request may still arrive.
    private async post<T>(run: Run, send: () => Promise<T>): Promise<T> {
        run.signal.throwIfAborted();
        const request = send();
        this.sending = request.catch(() => undefined);
        try {
            const answer = await request;
            run.signal.throwIfAborted();
            return answer;
        } catch {
            run.signal.throwIfAborted();
            throw new Failure("noAnswer");
        }
    }

    private async until(run: Run, met: (status: CapabilityStatus) => boolean, milliseconds: number, problem: Problem,
        counter?: "up" | "down"): Promise<CapabilityStatus> {
        const began = this.clock.now();
        while (true) {
            const status = await this.observe(run.signal);
            if (!status.connected || status.sessionId !== run.session) throw new Failure("disconnected");
            if (run.armed && !status.armed) throw new Failure("stoppedElsewhere");
            if (met(status)) return status;
            const elapsed = this.clock.now() - began;
            if (elapsed >= milliseconds) throw new Failure(problem);
            if (counter) this.card(run.id, { seconds: counter === "up" ? Math.floor(elapsed / 1000) : Math.ceil((milliseconds - elapsed) / 1000) });
            await this.clock.sleep(limits.step, run.signal);
        }
    }
}
