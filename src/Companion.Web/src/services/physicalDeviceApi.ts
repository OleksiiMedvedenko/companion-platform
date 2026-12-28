import { isDeviceStatus, isPhysicalAction, isSceneAction, isSessionId } from "../contracts/physicalDevice.ts";
import type { DeviceStatus, PhysicalAction, SceneAction } from "../contracts/physicalDevice.ts";

const base = "/api/physical-device/";
export class PhysicalUnavailable extends Error {
    readonly disabled: boolean;
    constructor(disabled: boolean) {
        super("Physical gateway unavailable");
        this.disabled = disabled;
    }
}

export async function getDeviceStatus(signal: AbortSignal): Promise<DeviceStatus> {
    const response = await fetch(base + "status", {
        signal, cache: "no-store", redirect: "error",
        headers: { Accept: "application/json", "X-Companion-Studio": "1" },
    });
    if (!response.ok) throw new PhysicalUnavailable(response.status === 503 || response.status === 404);
    const body: unknown = await response.json();
    if (!isDeviceStatus(body)) throw new Error("Invalid physical status");
    return body;
}

export async function sendDeviceAction(action: PhysicalAction | SceneAction, session: string, signal: AbortSignal): Promise<boolean> {
    if (!isSessionId(session) || !(isPhysicalAction(action) || isSceneAction(action))) throw new Error("Invalid physical action or session");
    const response = await fetch(base + action, {
        method: "POST", signal, cache: "no-store", redirect: "error",
        headers: { Accept: "application/json", "X-Companion-Studio": "1", "X-Companion-Session": session },
    });
    if (response.status !== 202 && response.status !== 409) throw new PhysicalUnavailable(false);
    const body: unknown = await response.json();
    if (!body || typeof body !== "object" || Object.keys(body).length !== 1 ||
        !("accepted" in body) || body.accepted !== (response.status === 202)) throw new Error("Invalid operator receipt");
    return body.accepted;
}
