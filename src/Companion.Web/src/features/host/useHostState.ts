import { useEffect, useState } from "react";
import type { PetState } from "../../contracts/petState";
import { getPetState } from "../../services/companionApi";
import { pollDelay } from "./pollTiming";

type HostState =
    | { status: "checking" | "offline"; state: null }
    | { status: "online"; state: PetState };
export function useHostState(): HostState {
    const [host, setHost] = useState<HostState>({
        status: "checking",
        state: null,
    });
    useEffect(() => {
        const lifecycle = new AbortController();
        let timer: number | undefined;
        let failures = 0;
        const poll = async () => {
            try {
                const state = await getPetState(
                    AbortSignal.any([
                        lifecycle.signal,
                        AbortSignal.timeout(2500),
                    ]),
                );
                failures = 0;
                if (!lifecycle.signal.aborted)
                    setHost({ status: "online", state });
            } catch {
                failures++;
                if (!lifecycle.signal.aborted)
                    setHost({ status: "offline", state: null });
            } finally {
                if (!lifecycle.signal.aborted)
                    timer = window.setTimeout(() => {
                        void poll();
                    }, pollDelay(failures));
            }
        };
        void poll();
        return () => {
            lifecycle.abort();
            window.clearTimeout(timer);
        };
    }, []);
    return host;
}
