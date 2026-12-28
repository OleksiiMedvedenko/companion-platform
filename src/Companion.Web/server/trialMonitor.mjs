import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";
import { isStudioRequest } from "./physicalDevice.mjs";

const prefix = "/api/trial/";
const script = fileURLToPath(new URL("../../../scripts/trial-monitor.py", import.meta.url));
export const trialSteps = ["connect", "photo", "arm", "tap", "watch", "sleep", "wake", "pet", "dress", "talk", "gestures", "stroke", "snap", "lively", "fault",
    "stop", "hold", "done", "early", "accepted", "timeout", "noPort", "lost"];

export const startMonitor = () => spawn("py", ["-3.12", "-B", script], { stdio: ["pipe", "pipe", "ignore"], windowsHide: true });

// Reads the robot over USB while the owner follows a trial. It never writes to the robot.
export function createTrialMonitor(start = startMonitor, now = Date.now) {
    let child = null, step = null, left = null, at = 0;
    const read = () => ({ running: child !== null, step, secondsLeft: left === null ? null : Math.max(0, left - Math.floor((now() - at) / 1000)) });
    const stop = () => {
        const old = child;
        child = null;
        old?.stdin.end();
        old?.kill();
    };
    const follow = () => {
        if (child) return false;
        step = left = null;
        const current = start();
        child = current;
        let rest = "";
        current.stdin.on("error", () => undefined);
        current.stdout.setEncoding("utf8");
        current.stdout.on("data", (text) => {
            const lines = (rest + text).split("\n");
            rest = lines.pop().slice(-1000);
            for (const line of child === current ? lines : []) {
                try {
                    const next = JSON.parse(line);
                    if (!trialSteps.includes(next.step) || !(next.left === null || (Number.isSafeInteger(next.left) && next.left >= 0))) continue;
                    step = next.step; left = next.left; at = now();
                } catch { /* Only complete, known steps are shown. */ }
            }
        });
        const ended = (failed) => {
            if (child !== current) return;
            child = null;
            if (failed || step === null) { step = "lost"; left = null; }
        };
        current.on("error", () => ended(true));
        current.on("close", (code) => ended(code !== 0));
        return true;
    };
    const middleware = (req, res, next) => {
        if (!req.url?.startsWith(prefix)) { next(); return; }
        const action = req.url.slice(prefix.length);
        const reading = action === "status";
        const answer = (code, body) => {
            res.writeHead(code, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store", "X-Content-Type-Options": "nosniff" });
            res.end(JSON.stringify(body));
        };
        if (!reading && action !== "start" && action !== "end") answer(404, { error: "not_found" });
        else if (!isStudioRequest(req, reading)) answer(403, { error: "forbidden" });
        else if (req.method !== (reading ? "GET" : "POST")) answer(400, { error: "invalid_request" });
        else if (action === "start" && !follow()) answer(409, read());
        else { if (action === "end") stop(); answer(200, read()); }
    };
    return { middleware, stop };
}

export function trialMonitorPlugin() {
    return {
        name: "companion-trial-monitor",
        configureServer(server) {
            const monitor = createTrialMonitor();
            server.middlewares.use(monitor.middleware);
            server.httpServer?.once("close", monitor.stop);
        },
    };
}
