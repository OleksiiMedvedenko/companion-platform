import react from "@vitejs/plugin-react";
import { defineConfig } from "vite";
import { physicalDevicePlugin } from "./server/physicalDevice.mjs";
import { trialMonitorPlugin } from "./server/trialMonitor.mjs";

const proxy = {
    "/api": "http://127.0.0.1:5080",
    "/health": "http://127.0.0.1:5080",
};

export default defineConfig({
    plugins: [react(), physicalDevicePlugin(), trialMonitorPlugin()],
    server: { host: "127.0.0.1", port: 5173, strictPort: true, proxy },
    preview: { host: "127.0.0.1", port: 4173, strictPort: true, proxy },
});
