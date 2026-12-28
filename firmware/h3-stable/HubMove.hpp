#pragma once
#include "../device/CapabilityWire.hpp"
#include "../h3-review/HeadMotion.hpp"

namespace koko::h3 {
// The device table behind the named moves. Nobody else knows an angle or a speed.
// PROVISIONAL: which way is the robot's own left is checked in the trial.
inline constexpr int ownLeft = 1;
constexpr HeadPath hub_path(device::HeadOrder order) {
    using device::HeadAction;
    HeadPath path;
    path.speed = order.normal ? 350 : 300;
    switch (order.action) {
    case HeadAction::nod: { // down twice, or up twice when there is no room below
        const int d = order.normal ? 110 : 70;
        path.legs = {{{0, -d}, {0, 0}, {0, -d}, {0, 0}}};
        path.count = 4; path.relative = true;
        break;
    }
    case HeadAction::shake: {
        const int d = order.normal ? 100 : 70;
        path.legs = {{{-d, 0}, {d, 0}, {-d, 0}, {0, 0}}};
        path.count = 4; path.relative = true;
        break;
    }
    case HeadAction::left: case HeadAction::right:
        path.legs[0].yaw = (order.action == HeadAction::left ? ownLeft : -ownLeft) * (order.normal ? 350 : 150);
        path.keepPitch = true;
        break;
    default: path.legs[0] = IdleHead::home; break;
    }
    return path;
}
// The answer to petting: up into the hand, a little down, up again.
constexpr HeadPath petting_path() {
    HeadPath path;
    path.legs = {{{0, 120}, {0, 70}, {0, 120}, {0, 0}}};
    path.count = 3; path.speed = 250;
    path.relative = path.gentle = true;
    return path;
}
}
