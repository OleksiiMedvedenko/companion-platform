import { useCallback, useEffect, useRef, useState } from "react";
import { armRobot, readCapabilities, readPhoto, requestCapability, stopOnLeave, stopRobot } from "../../services/capabilityApi";
import { browserClock, dailyIds, initialTests, RobotTests } from "./robotTests";
import type { TestId } from "./robotTests";

const transport = { read: readCapabilities, arm: armRobot, stop: stopRobot, leave: stopOnLeave, request: requestCapability, photo: readPhoto };
const images = { create: (photo: Blob) => URL.createObjectURL(photo), revoke: (url: string) => URL.revokeObjectURL(url) };

export function useRobotTests() {
    const [snapshot, setSnapshot] = useState(initialTests);
    const current = useRef<RobotTests | null>(null);
    useEffect(() => {
        const tests = new RobotTests(transport, setSnapshot, browserClock, images);
        current.current = tests;
        // Hiding the tab must not end a test: the simulator keys are in another window.
        const leave = () => tests.dispose();
        const back = (event: PageTransitionEvent) => { if (event.persisted) tests.start(); };
        window.addEventListener("pagehide", leave);
        window.addEventListener("pageshow", back);
        tests.start();
        return () => {
            window.removeEventListener("pagehide", leave);
            window.removeEventListener("pageshow", back);
            current.current = null;
            tests.dispose();
        };
    }, []);
    const run = useCallback((id: TestId) => void current.current?.run(id), []);
    return {
        snapshot,
        run,
        runDaily: () => void current.current?.runAll(dailyIds),
        stop: () => void current.current?.stop(),
    };
}
