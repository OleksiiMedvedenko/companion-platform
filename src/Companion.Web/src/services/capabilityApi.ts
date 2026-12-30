import { isCapabilityRequest, isCapabilityStatus, isReceipt, frameBytes, photoBytes } from "../contracts/capabilities.ts";
import type { CapabilityRequest, CapabilityStatus, Receipt } from "../contracts/capabilities.ts";
import { isSessionId } from "../contracts/physicalDevice.ts";
import { PhysicalUnavailable, sendDeviceAction } from "./physicalDeviceApi.ts";

const base = "/api/physical-device/";
const limit = (signal: AbortSignal | undefined, milliseconds: number) =>
    signal ? AbortSignal.any([signal, AbortSignal.timeout(milliseconds)]) : AbortSignal.timeout(milliseconds);

export async function readCapabilities(signal?: AbortSignal): Promise<CapabilityStatus> {
    const response = await fetch(base + "capabilities", {
        signal: limit(signal, 3000), cache: "no-store", redirect: "error",
        headers: { Accept: "application/json", "X-Companion-Studio": "1" },
    });
    if (!response.ok) throw new PhysicalUnavailable(response.status === 503 || response.status === 404);
    const body: unknown = await response.json();
    if (!isCapabilityStatus(body)) throw new Error("Invalid capability status");
    return body;
}

export async function requestCapability(action: CapabilityRequest, session: string): Promise<Receipt> {
    if (!isSessionId(session) || !isCapabilityRequest(action)) throw new Error("Invalid capability request or session");
    const response = await fetch(base + action, {
        method: "POST", signal: AbortSignal.timeout(3000), cache: "no-store", redirect: "error",
        headers: { Accept: "application/json", "X-Companion-Studio": "1", "X-Companion-Session": session },
    });
    if (response.status !== 202 && response.status !== 409) throw new PhysicalUnavailable(false);
    const body: unknown = await response.json();
    // While another request is in flight the bridge refuses without a Host reason.
    if (response.status === 409 && body && typeof body === "object" && Object.keys(body).length === 1 &&
        "accepted" in body && body.accepted === false) return { accepted: false, reason: "busy", requestId: null };
    if (!isReceipt(body, response.status === 202)) throw new Error("Invalid capability receipt");
    return body;
}

export const armRobot = (session: string) => sendDeviceAction("arm", session, AbortSignal.timeout(3000));
// Stop may first wait for one dispatched request, hence the longer limit.
export const stopRobot = (session: string) => sendDeviceAction("stop", session, AbortSignal.timeout(5500));

// Leaving the page: nobody waits for the answer, the browser still delivers it.
export function stopOnLeave(session: string): void {
    if (!isSessionId(session)) return;
    void fetch(base + "stop", {
        method: "POST", keepalive: true, cache: "no-store", redirect: "error",
        headers: { "X-Companion-Studio": "1", "X-Companion-Session": session },
    }).catch(() => undefined);
}

export async function readPhoto(session: string, id: string, signal: AbortSignal): Promise<Blob> {
    if (!isSessionId(session) || !isSessionId(id)) throw new Error("Invalid photo request");
    const response = await fetch(base + "camera/snapshot", {
        signal: limit(signal, 4000), cache: "no-store", redirect: "error",
        headers: { Accept: "image/bmp", "X-Companion-Studio": "1", "X-Companion-Session": session },
    });
    if (!response.ok || response.headers.get("Content-Type") !== "image/bmp" ||
        response.headers.get("X-Companion-Snapshot") !== id) throw new Error("Photo unavailable");
    const photo = await response.blob();
    if (photo.size !== photoBytes) throw new Error("Invalid photo");
    return photo;
}

// The next picture of the live view. The Host waits up to a second for one.
export async function nextFrame(session: string, after: number, signal: AbortSignal): Promise<{ number: number; picture: Blob } | null | "off"> {
    if (!isSessionId(session)) throw new Error("Invalid view request");
    const response = await fetch(base + "camera/frame", {
        signal: limit(signal, 4000), cache: "no-store", redirect: "error",
        headers: { Accept: "image/jpeg", "X-Companion-Studio": "1", "X-Companion-Session": session, "X-Companion-Frame": String(after) },
    });
    if (response.status === 204) return null;
    if (response.status === 410) return "off";
    const number = Number(response.headers.get("X-Companion-Frame"));
    if (!response.ok || response.headers.get("Content-Type") !== "image/jpeg" || !Number.isSafeInteger(number) || number < 1) throw new Error("Picture unavailable");
    const picture = await response.blob();
    if (picture.size < 4 || picture.size > frameBytes) throw new Error("Invalid picture");
    return { number, picture };
}
