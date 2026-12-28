import { useEffect, useState } from "react";
import { parseReadiness } from "./readiness";
import type { HostReadiness } from "./readiness";

// Reads only. Asks more often until the model is ready.
export function useReadiness(online: boolean): HostReadiness | null {
    const [host, setHost] = useState<HostReadiness | null>(null);
    useEffect(() => {
        if (!online) { setHost(null); return; }
        const controller = new AbortController();
        let timer = 0;
        const read = async () => {
            let next: HostReadiness | null = null;
            if (!document.hidden) {
                try {
                    const response = await fetch("/api/ready", { cache: "no-store", signal: AbortSignal.any([controller.signal, AbortSignal.timeout(5000)]) });
                    if (response.ok) next = parseReadiness(await response.json());
                } catch { /* Shown as not known yet. */ }
                if (controller.signal.aborted) return;
                setHost(next);
            }
            timer = window.setTimeout(() => void read(), next && next.model !== "notLoaded" && next.model !== "offline" ? 15_000 : 3000);
        };
        void read();
        return () => { controller.abort(); window.clearTimeout(timer); };
    }, [online]);
    return host;
}
