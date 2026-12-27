#pragma once

#include "HeadTouchDetector.hpp"
#include "SharedBusGate.hpp"
#include <array>
#include <cstdint>

namespace koko::h3 {
struct HeadRegisterWrite {
    std::uint8_t reg;
    std::uint8_t value;
};

// Vendor setup at REF-003 1f49cfe and REF-004 e2f3b02 (Si12T.cpp), low type, level 3.
// The vendor also reads registers back but ignores the values, so those reads are omitted.
inline constexpr std::array<HeadRegisterWrite, 14> head_setup_writes{{
    {0x0A, 0x00}, {0x0B, 0x00}, {0x0C, 0x00}, {0x0D, 0x00}, {0x0E, 0x00}, {0x0F, 0x00},
    {0x09, 0x0F}, {0x09, 0x07},
    {0x08, 0x22},
    {0x02, 0x33}, {0x03, 0x33}, {0x04, 0x33}, {0x05, 0x33}, {0x06, 0x33}}};

constexpr bool head_write_allowed(HeadRegisterWrite write) {
    for (const auto& allowed : head_setup_writes)
        if (allowed.reg == write.reg && allowed.value == write.value) return true;
    return false;
}

inline constexpr std::uint32_t head_settle_ms = 200;
inline constexpr std::uint32_t head_poll_ms = 50;
// PROVISIONAL error policy.
inline constexpr std::uint32_t head_backoff_first_ms = 100;
inline constexpr std::uint32_t head_backoff_max_ms = 1000;
inline constexpr std::uint8_t head_fault_failures = 5;

// Adapter for one device at head_sensor_address, 100 kHz. Transfers must be synchronous with a
// short timeout and return false on any error. Callers can only reach the allowlisted access.
class HeadTouchBus {
public:
    bool write(HeadRegisterWrite write) noexcept {
        return head_write_allowed(write) && write_register(write.reg, write.value);
    }
    bool read_output(std::uint8_t& raw) noexcept { return read_register(head_output_register, raw); }

protected:
    ~HeadTouchBus() = default;

private:
    virtual bool write_register(std::uint8_t reg, std::uint8_t value) noexcept = 0;
    virtual bool read_register(std::uint8_t reg, std::uint8_t& value) noexcept = 0;
};

// Failure count, retry schedule and latched fault. Only a good sensor read clears the count.
class HeadTouchHealth {
public:
    constexpr bool due(std::uint32_t now) const { return now - since_ >= delay_; }
    constexpr bool backing_off(std::uint32_t now) const { return failures_ > 0 && !due(now); }
    constexpr void schedule(std::uint32_t now, std::uint32_t delay) {
        since_ = now;
        delay_ = delay;
    }
    constexpr void read_ok(std::uint32_t now) {
        failures_ = 0;
        schedule(now, head_poll_ms);
    }
    constexpr void failed(std::uint32_t now) {
        ++errors_;
        std::uint32_t delay = head_backoff_first_ms;
        for (std::uint8_t i = 0; i < failures_ && delay < head_backoff_max_ms; ++i) delay *= 2;
        schedule(now, delay < head_backoff_max_ms ? delay : head_backoff_max_ms);
        if (failures_ < head_fault_failures) ++failures_;
    }
    constexpr bool faulted() const { return failures_ >= head_fault_failures; }
    constexpr void recover() {
        failures_ = 0;
        delay_ = 0;
    }
    constexpr std::uint32_t errors() const { return errors_; }
    constexpr std::uint8_t failures() const { return failures_; }

private:
    std::uint32_t since_ = 0, delay_ = 0, errors_ = 0;
    std::uint8_t failures_ = 0;
};

enum class HeadTouchStatus : std::uint8_t { ok, touched, not_ready, waiting, busy, bus_error, faulted };

// One owner task. Never waits: the caller polls again after waiting, busy or bus_error.
// The sensor cannot report a lost setup, so run setup() again after any power loss.
class HeadTouch {
public:
    HeadTouch(SharedBusGate& gate, HeadTouchBus& bus) noexcept : gate_(gate), bus_(bus) {}
    HeadTouch(const HeadTouch&) = delete;
    HeadTouch& operator=(const HeadTouch&) = delete;

    // Writes sensor registers. Only an explicit caller action may run it.
    HeadTouchStatus setup(std::uint32_t now) noexcept {
        if (health_.faulted()) return HeadTouchStatus::faulted;
        if (health_.backing_off(now)) return HeadTouchStatus::waiting;
        SharedBusGate::Lease lease(gate_);
        if (!lease) return note_busy();
        ready_ = false;
        detector_.ignore_current_touch();
        for (const auto& write : head_setup_writes)
            if (!bus_.write(write)) return note_error(now);
        ready_ = true;
        health_.schedule(now, head_settle_ms);
        return HeadTouchStatus::ok;
    }

    // Reads at most one byte. event is valid only for touched.
    HeadTouchStatus poll(std::uint32_t now, HeadTouchEvent& event) noexcept {
        if (health_.faulted()) return HeadTouchStatus::faulted;
        if (!ready_) return HeadTouchStatus::not_ready;
        if (!health_.due(now)) return HeadTouchStatus::waiting;
        std::uint8_t raw = 0;
        {
            SharedBusGate::Lease lease(gate_);
            if (!lease) return note_busy();
            if (!bus_.read_output(raw)) return note_error(now);
        }
        health_.read_ok(now);
        return detector_.sample(now, raw, event) ? HeadTouchStatus::touched : HeadTouchStatus::ok;
    }

    void ignore_current_touch() noexcept { detector_.ignore_current_touch(); }

    // Clears a latched fault without bus access. setup() is required again.
    void recover() noexcept {
        health_.recover();
        ready_ = false;
        detector_.ignore_current_touch();
    }

    bool touching() const noexcept { return ready_ && detector_.touching(); }
    std::uint32_t touch_started() const noexcept { return detector_.started(); }
    bool ready() const noexcept { return ready_ && !health_.faulted(); }
    bool faulted() const noexcept { return health_.faulted(); }
    std::uint32_t errors() const noexcept { return health_.errors(); }
    std::uint32_t busy_count() const noexcept { return busy_; }
    std::uint32_t dropped() const noexcept { return detector_.dropped(); }
    std::uint32_t interrupted() const noexcept { return detector_.interrupted(); }

private:
    HeadTouchStatus note_busy() noexcept {
        ++busy_;
        return HeadTouchStatus::busy;
    }
    HeadTouchStatus note_error(std::uint32_t now) noexcept {
        health_.failed(now);
        return health_.faulted() ? HeadTouchStatus::faulted : HeadTouchStatus::bus_error;
    }

    SharedBusGate& gate_;
    HeadTouchBus& bus_;
    HeadTouchDetector detector_;
    HeadTouchHealth health_;
    std::uint32_t busy_ = 0;
    bool ready_ = false;
};
}
