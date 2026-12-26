#pragma once
#include "../h3-review/RailProbe.hpp"

namespace koko::h3 {
// Both reads must say off. Everything else refuses all capabilities until reboot.
struct BootRail {
    RailReport before{}, after{};
    bool busReleased = false;  // the temporary bus was gone before the display started
    constexpr bool allowed() const {
        return busReleased && before.verdict == RailVerdict::off && after.verdict == RailVerdict::off;
    }
};

// Boot only. Waits up to about 1.5 s while the PY32 does not answer.
template<class Clock, class Wait>
RailReport readRail(SharedBusGate& gate, RailReadBus& bus, Clock clock, Wait wait) {
    RailProbe probe(gate, bus);
    while (!probe.step(clock())) wait();
    return probe.report();
}
}
