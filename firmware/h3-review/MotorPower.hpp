#pragma once
#include "RailProbe.hpp"

// Motor power switch, PY32 pin 0.
namespace koko::h3 {
class MotorPowerBus : public RailReadBus {
public:
    // One byte at 100 kHz to the PY32, false on any error.
    virtual bool write_register(std::uint8_t reg, std::uint8_t value) noexcept = 0;
    virtual void pause() noexcept = 0; // about 2 ms
protected:
    ~MotorPowerBus() = default;
};

enum class PowerResult : std::uint8_t { ok, busy, failed };

// What the last on() saw, for the report. reg 0 means that every step worked.
struct PowerTrace {
    static constexpr std::array<std::uint8_t, 5> registers{0x03, 0x05, 0x07, 0x09, 0x0B};
    std::uint8_t reg = 0, wanted = 0, got = 0, errors = 0, slowest = 0; // slowest: tries of one step
    bool level = false;                                                  // the input register followed
    std::array<std::uint8_t, registers.size()> after{};                  // before anything is switched off again
};

// Changes bit 0 of four registers and keeps every other pin. "ok" means the
// registers read back as expected. It does not prove a voltage.
// The chip may need a moment after a write, so each step is repeated for a short time.
class MotorPower {
public:
    static constexpr int tries = 6;
    MotorPower(SharedBusGate& gate, MotorPowerBus& bus) noexcept : gate_(gate), bus_(bus) {}
    MotorPower(const MotorPower&) = delete;
    MotorPower& operator=(const MotorPower&) = delete;

    // The pin is driven low before the pull-up, so power appears only at the last write.
    // The input register is only noted: the vendor never reads it, and a servo answers or not.
    PowerResult on() noexcept {
        SharedBusGate::Lease lease(gate_);
        if (!lease) return PowerResult::busy;
        trace_ = {};
        const bool ok = set(output, false, &trace_) && set(direction, true, &trace_) && set(pullDown, false, &trace_) &&
            set(pullUp, true, &trace_) && set(output, true, &trace_);
        if (ok) trace_.level = level(true);
        for (std::size_t i = 0; i < trace_.after.size(); ++i)
            (void)bus_.read_register(rail_py32_address, PowerTrace::registers[i], trace_.after[i]);
        if (ok) return PowerResult::ok;
        force_off();
        return PowerResult::failed;
    }
    // Tries every step even after an error. Repeat until ok: a failure may leave power on.
    PowerResult off() noexcept {
        SharedBusGate::Lease lease(gate_);
        if (!lease) return PowerResult::busy;
        return force_off() ? PowerResult::ok : PowerResult::failed;
    }
    const PowerTrace& trace() const noexcept { return trace_; } // for the task that calls on()

private:
    static constexpr std::uint8_t direction = 0x03, output = 0x05, input = 0x07, pullUp = 0x09, pullDown = 0x0B;
    bool force_off() noexcept {
        const bool low = set(output, false), driven = set(direction, true), released = set(pullUp, false);
        return low && driven && released && level(false);
    }
    // Writes only while the register differs. A failed read never leads to a write.
    bool set(std::uint8_t reg, bool bit, PowerTrace* trace = nullptr) noexcept {
        std::uint8_t value = 0, errors = 0;
        for (int i = 0; i < tries; ++i) {
            if (i > 1) bus_.pause(); // the first read back comes at once
            if (!bus_.read_register(rail_py32_address, reg, value)) { ++errors; continue; }
            const auto wanted = static_cast<std::uint8_t>((value & ~1) | (bit ? 1 : 0));
            if (value == wanted) {
                if (trace) { trace->errors = static_cast<std::uint8_t>(trace->errors + errors); if (i > trace->slowest) trace->slowest = static_cast<std::uint8_t>(i); }
                return true;
            }
            if (!bus_.write_register(reg, wanted)) ++errors;
        }
        if (trace) { trace->reg = reg; trace->wanted = bit; trace->got = value; trace->errors = static_cast<std::uint8_t>(trace->errors + errors); }
        return false;
    }
    bool level(bool high) noexcept {
        std::uint8_t value = 0;
        for (int i = 0; i < tries; ++i) {
            if (i) bus_.pause();
            if (bus_.read_register(rail_py32_address, input, value) && ((value & 1) != 0) == high) return true;
        }
        return false;
    }
    SharedBusGate& gate_;
    MotorPowerBus& bus_;
    PowerTrace trace_{};
};
}
