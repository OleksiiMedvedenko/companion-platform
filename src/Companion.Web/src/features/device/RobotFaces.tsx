import type { HubMessages } from "../../localization/hubMessages";
import type { usePhysicalDevice } from "./usePhysicalDevice";

type Props = { t: HubMessages; device: ReturnType<typeof usePhysicalDevice>; allowed: boolean };

// One switch for the conversation faces on the robot. It activates the robot first when needed.
export function RobotFaces({ t, device, allowed }: Props) {
    const { status, facesWanted } = device;
    const shown = status?.dialogExpressions ?? false;
    const usable = status?.connected === true && status.expressionsSupported;
    const note = facesWanted ? t.facesStarting : device.facesFailed ? t.facesFailed : !status ? null : !status.connected ? t.facesGone :
        !status.expressionsSupported ? t.facesOld : !allowed ? t.facesHeld : shown ? t.facesOn : t.facesHint;
    return (
        <div className="robot-faces">
            <label className="toggle">
                <input type="checkbox" checked={shown || facesWanted} disabled={facesWanted ? false : !usable || (!shown && !allowed)}
                    onChange={(event) => device.showFaces(event.target.checked)} />
                {t.facesTitle}
            </label>
            <small role="status">{note}</small>
        </div>
    );
}
