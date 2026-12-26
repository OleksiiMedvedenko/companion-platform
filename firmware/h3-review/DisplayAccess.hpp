#pragma once

#include "SharedBusGate.hpp"

namespace koko::h3 {
enum class DisplayResult { ok, busy, failed };

// Startup and LCD touch use I2C, so they share the gate with camera start/stop
// and head reads. Drawing is SPI only and has one owner, the display thread. It
// takes no gate: Stop must redraw even while camera start/stop holds the bus.
// A busy touch is an unknown state. Keep the previous sample, not "released".
template<class Adapter>
class DisplayAccess {
public:
    DisplayAccess(Adapter& adapter, SharedBusGate& gate) : adapter_(adapter), gate_(gate) {}
    DisplayResult begin() { return run([this] { return adapter_.begin(); }); }
    DisplayResult touch(bool& pressed) {
        pressed = false;
        return run([&] { pressed = adapter_.touch(); return true; });
    }
    DisplayResult present() { return adapter_.present() ? DisplayResult::ok : DisplayResult::failed; }
private:
    template<class Operation>
    DisplayResult run(Operation operation) {
        SharedBusGate::Lease lease(gate_);
        if (!lease) return DisplayResult::busy;
        return operation() ? DisplayResult::ok : DisplayResult::failed;
    }
    Adapter& adapter_;
    SharedBusGate& gate_;
};
}
