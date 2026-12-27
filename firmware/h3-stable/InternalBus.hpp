#pragma once
#include <driver/i2c_master.h>
#include "BootRail.hpp"
#include "../h3-review/HeadTouch.hpp"
#include "../h3-review/MotorPower.hpp"

namespace koko::h3 {
// Internal I2C port 1. M5GFX owns the bus from display.init() on; the devices
// here only borrow it. All transfers are synchronous and run under SharedBusGate.
bool borrowInternalBus(i2c_master_bus_handle_t& bus);

class InternalDevice {
public:
    explicit InternalDevice(std::uint8_t address) : address_(address) {}
    bool attach(i2c_master_bus_handle_t bus);
    bool detach();
    bool read(std::uint8_t reg, std::uint8_t& value);
    bool write(std::uint8_t reg, std::uint8_t value);
private:
    bool usable() const;
    std::uint8_t address_;
    i2c_master_bus_handle_t bus_ = nullptr;
    i2c_master_dev_handle_t device_ = nullptr;
};

// PY32 and AW9523, read only.
class RailBus final : public RailReadBus {
public:
    bool attach(i2c_master_bus_handle_t bus) { return py32_.attach(bus) && aw9523_.attach(bus); }
    bool detach() { const bool ok = py32_.detach(); return aw9523_.detach() && ok; }
    bool read_register(std::uint8_t address, std::uint8_t reg, std::uint8_t& value) noexcept override;
private:
    InternalDevice py32_{rail_py32_address}, aw9523_{rail_aw9523_address};
};

// PY32 for MotorPower only. The one class that may write to it.
class MotorBus final : public MotorPowerBus {
public:
    bool attach(i2c_master_bus_handle_t bus) { return device_.attach(bus); }
    bool detach() { return device_.detach(); }
    void pause() noexcept override;
    bool ready(); // borrows the bus on first use
    bool read_register(std::uint8_t address, std::uint8_t reg, std::uint8_t& value) noexcept override {
        return address == rail_py32_address && device_.read(reg, value);
    }
private:
    bool write_register(std::uint8_t reg, std::uint8_t value) noexcept override;
    InternalDevice device_{rail_py32_address};
    bool attached_ = false;
};

// Attached by the first setup write, which only a grant can cause.
class HeadBus final : public HeadTouchBus {
private:
    bool write_register(std::uint8_t reg, std::uint8_t value) noexcept override;
    bool read_register(std::uint8_t reg, std::uint8_t& value) noexcept override { return device_.read(reg, value); }
    InternalDevice device_{head_sensor_address};
};

// Before display.init() nobody owns the port and M5GFX probes the pins in
// software. A temporary master is created, used and deleted again.
// If the rail does not read off, for example after a crash during a motor test,
// it is switched off here. This boot stays locked anyway.
bool readRailBeforeDisplay(SharedBusGate& gate, RailReport& report);
void readRailAfterDisplay(SharedBusGate& gate, RailReport& report);
}
