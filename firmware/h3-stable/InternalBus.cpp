#include "h3-stable/InternalBus.hpp"
#include "h3-review/K151Pins.hpp"
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace koko::h3 {
namespace {
constexpr int transferMs = 20;
std::uint32_t milliseconds() { return static_cast<std::uint32_t>(esp_timer_get_time() / 1000); }
void pause() { vTaskDelay(pdMS_TO_TICKS(10)); }
}

bool borrowInternalBus(i2c_master_bus_handle_t& bus) {
    bus = nullptr;
    return i2c_master_get_bus_handle(k151_i2c_port, &bus) == ESP_OK && bus;
}

bool InternalDevice::attach(i2c_master_bus_handle_t bus) {
    if (device_ || !bus) return false;
    i2c_device_config_t config{};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = address_;
    config.scl_speed_hz = 100000;
    if (i2c_master_bus_add_device(bus, &config, &device_) != ESP_OK) { device_ = nullptr; return false; }
    bus_ = bus;
    return true;
}
bool InternalDevice::detach() {
    if (device_ && i2c_master_bus_rm_device(device_) != ESP_OK) return false;
    device_ = nullptr; bus_ = nullptr;
    return true;
}
// A device handle dies with its bus. Refuse if the owner ever replaced it.
bool InternalDevice::usable() const {
    i2c_master_bus_handle_t current = nullptr;
    return device_ && borrowInternalBus(current) && current == bus_;
}
bool InternalDevice::read(std::uint8_t reg, std::uint8_t& value) {
    return usable() && i2c_master_transmit_receive(device_, &reg, 1, &value, 1, transferMs) == ESP_OK;
}
bool InternalDevice::write(std::uint8_t reg, std::uint8_t value) {
    const std::uint8_t bytes[]{reg, value};
    return usable() && i2c_master_transmit(device_, bytes, sizeof bytes, transferMs) == ESP_OK;
}

bool RailBus::read_register(std::uint8_t address, std::uint8_t reg, std::uint8_t& value) noexcept {
    if (address == rail_py32_address) return py32_.read(reg, value);
    return address == rail_aw9523_address && aw9523_.read(reg, value);
}
bool MotorBus::write_register(std::uint8_t reg, std::uint8_t value) noexcept { return device_.write(reg, value); }
void MotorBus::pause() noexcept { vTaskDelay(pdMS_TO_TICKS(2)); }
bool MotorBus::ready() {
    i2c_master_bus_handle_t bus = nullptr;
    if (!attached_) attached_ = borrowInternalBus(bus) && attach(bus);
    return attached_;
}
bool HeadBus::write_register(std::uint8_t reg, std::uint8_t value) noexcept {
    if (device_.write(reg, value)) return true;
    i2c_master_bus_handle_t bus = nullptr;
    // attach() refuses when the device is already attached: that was a real error.
    return borrowInternalBus(bus) && device_.attach(bus) && device_.write(reg, value);
}

bool readRailBeforeDisplay(SharedBusGate& gate, RailReport& report) {
    i2c_master_bus_config_t config{};
    config.i2c_port = k151_i2c_port;
    config.sda_io_num = static_cast<gpio_num_t>(k151_i2c_sda);
    config.scl_io_num = static_cast<gpio_num_t>(k151_i2c_scl);
    config.clk_source = I2C_CLK_SRC_DEFAULT;
    config.glitch_ignore_cnt = 7;
    config.flags.enable_internal_pullup = true;
    i2c_master_bus_handle_t bus = nullptr;
    if (i2c_new_master_bus(&config, &bus) != ESP_OK) return false;
    RailBus rail;
    if (rail.attach(bus)) report = readRail(gate, rail, milliseconds, pause);
    bool released = rail.detach();
    if (report.verdict != RailVerdict::off) {
        MotorBus motors;
        MotorPower power(gate, motors);
        if (motors.attach(bus))
            for (int i = 0; i < 3 && power.off() != PowerResult::ok; ++i) pause();
        released = motors.detach() && released;
    }
    return released && i2c_del_master_bus(bus) == ESP_OK;
}
void readRailAfterDisplay(SharedBusGate& gate, RailReport& report) {
    i2c_master_bus_handle_t bus = nullptr;
    RailBus rail;
    if (borrowInternalBus(bus) && rail.attach(bus)) report = readRail(gate, rail, milliseconds, pause);
    rail.detach();
}
}
