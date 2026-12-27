#pragma once
#include "RailProbe.hpp"

// Motor power switch, PY32 pin 0. PC review only: in no device image.
namespace koko::h3 {
class MotorPowerBus : public RailReadBus {
public:
    // One byte at 100 kHz to the PY32, false on any error.
    virtual bool write_register(std::uint8_t reg, std::uint8_t value) noexcept = 0;
protected:
    ~MotorPowerBus() = default;
};

enum class PowerResult : std::uint8_t { ok, busy, failed };

// Changes bit 0 of four registers and keeps every other pin. "ok" means the
// registers read back as expected. It does not prove a voltage.
class MotorPower {
public:
    MotorPower(SharedBusGate& gate, MotorPowerBus& bus) noexcept : gate_(gate), bus_(bus) {}
    MotorPower(const MotorPower&) = delete;
    MotorPower& operator=(const MotorPower&) = delete;

    // The pin is driven low before the pull-up, so power appears only at the last write.
    PowerResult on() noexcept {
        SharedBusGate::Lease lease(gate_);
        if (!lease) return PowerResult::busy;
        if (set(output, false) && set(direction, true) && set(pullDown, false) && set(pullUp, true) &&
            set(output, true) && level(true)) return PowerResult::ok;
        force_off();
        return PowerResult::failed;
    }
    // Tries every step even after an error. Repeat until ok: a failure may leave power on.
    PowerResult off() noexcept {
        SharedBusGate::Lease lease(gate_);
        if (!lease) return PowerResult::busy;
        return force_off() ? PowerResult::ok : PowerResult::failed;
    }

private:
    static constexpr std::uint8_t direction = 0x03, output = 0x05, input = 0x07, pullUp = 0x09, pullDown = 0x0B;
    bool force_off() noexcept {
        const bool low = set(output, false), driven = set(direction, true), released = set(pullUp, false);
        return low && driven && released && level(false);
    }
    bool set(std::uint8_t reg, bool bit) noexcept {
        std::uint8_t value = 0;
        if (!bus_.read_register(rail_py32_address, reg, value)) return false;
        const auto wanted = static_cast<std::uint8_t>((value & ~1) | (bit ? 1 : 0));
        if (wanted != value && !bus_.write_register(reg, wanted)) return false;
        return bus_.read_register(rail_py32_address, reg, value) && value == wanted;
    }
    bool level(bool high) noexcept {
        std::uint8_t value = 0;
        return bus_.read_register(rail_py32_address, input, value) && ((value & 1) != 0) == high;
    }
    SharedBusGate& gate_;
    MotorPowerBus& bus_;
};
}
