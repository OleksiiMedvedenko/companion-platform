// Head sensor under a grant and LCD hold while the shared bus is busy.
#include "../h2-stable/StableLifecycle.hpp"
#include "../KoKoH1/src/FaceState.hpp"
#include "../h3-stable/LocalInputs.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <vector>
using namespace koko::h3;
using koko::stable::Lifecycle;

struct FakeHead final : HeadTouchBus {
    unsigned writes = 0, reads = 0;
    bool writeOk = true, readOk = true;
    std::uint8_t raw = 0;
    bool write_register(std::uint8_t, std::uint8_t) noexcept override { ++writes; return writeOk; }
    bool read_register(std::uint8_t reg, std::uint8_t& value) noexcept override {
        assert(reg == head_output_register);
        ++reads; value = raw; return readOk;
    }
};
struct FakeLcd {
    bool pressed = false;
    unsigned reads = 0;
    bool begin() { return true; }
    bool touch() { ++reads; return pressed; }
    bool present() { return true; }
};

void head() {
    using Result = HeadControl::Result;
    SharedBusGate gate;
    FakeHead bus;
    HeadControl control(gate, bus);
    HeadTouchEvent event;
    std::uint32_t now = 0;
    const auto run = [&](std::uint32_t ms, bool granted, bool local = false) {
        for (const auto end = now + ms; now < end; now += 5) {
            const auto result = control.step(now, local, granted, event);
            if (result != Result::none) { now += 5; return result; }
        }
        return Result::none;
    };
    assert(run(5000, false) == Result::none && bus.writes == 0 && bus.reads == 0); // never without a user
    { // Camera init holds the bus: no access, no fault.
        SharedBusGate::Lease camera(gate);
        assert(run(1000, true) == Result::none && bus.writes == 0);
    }
    assert(run(100, true) == Result::none && bus.writes == head_setup_writes.size() && bus.reads == 0);
    assert(run(500, true) == Result::none && bus.reads > 0);
    bus.raw = 1; assert(run(300, true) == Result::none);
    bus.raw = 0; assert(run(300, true) == Result::touched && event.zone == 1 && event.held_ms >= 250);
    // A finger that is already there when a new grant starts is ignored.
    const auto reads = bus.reads;
    bus.raw = 1; assert(run(3000, false) == Result::none && bus.reads == reads);
    assert(run(1000, true) == Result::none && bus.writes == 2 * head_setup_writes.size());
    bus.raw = 0; assert(run(1000, true) == Result::none);
    // Read failures latch once. Only a new grant tries again.
    bus.readOk = false; assert(run(10000, true) == Result::readFailed);
    assert(run(1000, false) == Result::none);
    bus.readOk = true; bus.writeOk = false;
    const auto writes = bus.writes;
    assert(run(10000, true) == Result::setupFailed && bus.writes - writes == head_fault_failures);
    assert(run(1000, false) == Result::none);
    bus.writeOk = true;
    assert(run(1000, true) == Result::none && bus.writes == writes + head_fault_failures + head_setup_writes.size());
}

void localHead() {
    using Result = HeadControl::Result;
    SharedBusGate gate;
    FakeHead bus;
    HeadControl control(gate, bus);
    HeadTouchEvent event;
    std::uint32_t now = 0;
    const auto run = [&](std::uint32_t ms, bool local, bool granted) {
        for (const auto end = now + ms; now < end; now += 5) {
            const auto result = control.step(now, local, granted, event);
            if (result != Result::none) { now += 5; return result; }
        }
        return Result::none;
    };
    // Without a grant the touch is seen at once and never reported.
    run(500, true, false);
    bus.raw = 1; const auto from = now;
    while (!control.touching()) { assert(now - from <= 110); run(5, true, false); }
    // A stroke over all zones, with one empty sample between them, is one touch.
    for (const std::uint8_t raw : {1, 4, 0, 4, 16, 0, 16}) { bus.raw = raw; run(50, true, false); assert(control.touching()); }
    assert(control.touchedMs(now) >= 350);
    bus.raw = 0; assert(run(300, true, false) == Result::none && !control.touching());
    // The grant arrives or ends during a touch: no report.
    run(2000, true, false);
    bus.raw = 1; run(300, true, false); run(300, true, true);
    bus.raw = 0; assert(run(300, true, true) == Result::none);
    bus.raw = 1; run(300, true, true); run(50, true, false); run(100, true, true);
    bus.raw = 0; assert(run(300, true, true) == Result::none);
    run(2000, true, true);
    bus.raw = 1; run(300, true, true);
    bus.raw = 0; assert(run(300, true, true) == Result::touched);
    assert(bus.writes == head_setup_writes.size()); // grants do not repeat the setup
    // A broken sensor stays off quietly until a grant asks for it.
    bus.readOk = false; assert(run(10000, true, false) == Result::none && control.failed());
    const auto reads = bus.reads; run(1000, true, false); assert(bus.reads == reads);
    assert(run(10000, true, true) == Result::readFailed);
    // Switched off: no bus access and no touch left over.
    bus.readOk = true; run(100, true, false); run(500, true, true);
    bus.raw = 1; run(300, true, true); assert(control.touching());
    const auto before = bus.reads; run(1000, false, false);
    assert(!control.touching() && bus.reads == before);
}

struct Panel {
    SharedBusGate gate;
    FakeLcd lcd;
    DisplayAccess<FakeLcd> access{lcd, gate};
    LcdSample sample;
    koko::FaceState face{0};
    Lifecycle life;
    std::uint64_t now = 0;
    Panel() {
        life.begin(false, 0);
        run(100, false); run(2100, true); run(100, false);
        assert(life.state() == Lifecycle::State::window && life.provisioned(now));
        run(100, false);
    }
    // Returns the time of the local stop, or 0.
    std::uint64_t run(std::uint32_t ms, bool pressed) {
        lcd.pressed = pressed;
        for (const auto end = now + ms; now < end; now += 5) {
            const bool raw = sample.read(access);
            face.update(static_cast<std::uint32_t>(now), raw);
            if (life.sample(now, raw, face.stablePressed()) == Lifecycle::Action::localStop) return now;
        }
        return 0;
    }
};
void hold() {
    { // Camera start blocks sampling in the middle of a hold: same deadline.
        Panel p;
        const auto from = p.now;
        assert(!p.run(500, true));
        { SharedBusGate::Lease camera(p.gate); const auto reads = p.lcd.reads; assert(!p.run(400, true) && p.lcd.reads == reads); }
        const auto at = p.run(3000, true);
        assert(at && at - from <= Lifecycle::holdMs + 100);
    }
    { // The hold ends in the stop even if the camera still has the bus.
        Panel p;
        p.run(500, true);
        SharedBusGate::Lease camera(p.gate);
        assert(p.run(3000, true));
    }
    { // A press that starts while the bus is busy counts from the first sample after it.
        Panel p;
        { SharedBusGate::Lease camera(p.gate); assert(!p.run(400, true)); }
        const auto from = p.now, at = p.run(3000, true);
        assert(at && at - from <= Lifecycle::holdMs + 100);
    }
    { // A release inside the busy time is seen right after and is no stop.
        Panel p;
        p.run(500, true);
        { SharedBusGate::Lease camera(p.gate); assert(!p.run(400, false)); }
        assert(!p.run(3000, false) && p.life.state() == Lifecycle::State::running);
        assert(p.run(3000, true));
    }
}
int main() { head(); localHead(); hold(); std::puts("local inputs"); }
