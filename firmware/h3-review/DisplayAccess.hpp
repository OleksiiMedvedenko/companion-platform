#pragma once

#include "SharedBusGate.hpp"

namespace koko::h3 {
enum class DisplayResult { ok, busy, failed };

// Every display entry uses the same gate as camera start/stop and head reads.
template<class Adapter>
class DisplayAccess {
public:
    DisplayAccess(Adapter& adapter, SharedBusGate& gate) : adapter_(adapter), gate_(gate) {}
    DisplayResult begin() { return run([this] { return adapter_.begin(); }); }
    DisplayResult touch(bool& pressed) {
        pressed = false;
        return run([&] { pressed = adapter_.touch(); return true; });
    }
    DisplayResult present() { return run([this] { return adapter_.present(); }); }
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
