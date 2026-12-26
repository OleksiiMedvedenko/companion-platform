#pragma once

#include "SharedBusGate.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace koko::h3 {
inline constexpr std::uint8_t rail_py32_address = 0x6F;
inline constexpr std::uint8_t rail_aw9523_address = 0x58;
// Version, then low/high pairs: direction, output, input, pull-up, pull-down. Bit 0 is pin 0, VM EN.
inline constexpr std::array<std::uint8_t, 11> rail_py32_registers{
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C};
// Output P0, P1 and direction P0, P1.
inline constexpr std::array<std::uint8_t, 4> rail_aw9523_registers{0x02, 0x03, 0x04, 0x05};

// The vendor waits about 1.2 s for the PY32. Eight attempts span 1.4 s.
inline constexpr std::uint8_t rail_max_attempts = 8;
inline constexpr std::uint32_t rail_retry_ms = 200;

// Read-only by design: do not add a write method. One byte per transfer, 100 kHz, short timeout,
// false on any error. Register auto-increment is unverified, so no block reads.
class RailReadBus {
public:
    virtual bool read_register(std::uint8_t address, std::uint8_t reg, std::uint8_t& value) noexcept = 0;

protected:
    ~RailReadBus() = default;
};

// off and on describe registers only. They do not prove a voltage.
enum class RailVerdict : std::uint8_t { unknown, off, on };
enum class RailReason : std::uint8_t {
    not_run, bus_busy, read_error, bad_version, unstable, implausible, contradictory,
    driven_low, floating_low, driven_high, floating_high
};

struct RailPass {
    std::array<std::uint8_t, rail_py32_registers.size()> py32{};
    std::array<std::uint8_t, rail_aw9523_registers.size()> aw9523{};
    std::uint8_t count = 0; // bytes actually read, PY32 first
};

struct RailReport {
    RailVerdict verdict = RailVerdict::unknown;
    RailReason reason = RailReason::not_run;
    std::uint8_t attempts = 0;
    std::array<RailPass, 2> passes{};
};

constexpr bool rail_version_valid(std::uint8_t version) { return version != 0x00 && version != 0xFF; }

template <class Bytes>
constexpr bool rail_uniform(const Bytes& bytes) {
    for (const auto value : bytes)
        if (value != bytes[0]) return false;
    return true;
}

// Expects two complete passes with a valid version.
constexpr RailReason classify_rail(const RailPass& first, const RailPass& second) {
    for (std::size_t i = 0; i < first.py32.size(); ++i)
        if (first.py32[i] != second.py32[i]) return RailReason::unstable;
    for (std::size_t i = 0; i < first.aw9523.size(); ++i)
        if (first.aw9523[i] != second.aw9523[i]) return RailReason::unstable;
    // A stuck bus or register pointer returns one value everywhere.
    if (rail_uniform(first.py32) || (rail_uniform(first.aw9523) && first.aw9523[0] == 0xFF))
        return RailReason::implausible;
    const auto pin0 = [&](std::size_t index) { return (first.py32[index] & 1) != 0; };
    const bool output = pin0(1), latch = pin0(3), level = pin0(5), up = pin0(7), down = pin0(9);
    if (up && down) return RailReason::contradictory;
    if (output) {
        if (latch != level) return RailReason::contradictory;
        return level ? RailReason::driven_high : RailReason::driven_low;
    }
    if (level ? down : up) return RailReason::contradictory;
    return level ? RailReason::floating_high : RailReason::floating_low;
}

constexpr RailVerdict rail_verdict(RailReason reason) {
    switch (reason) {
    case RailReason::driven_low:
    case RailReason::floating_low: return RailVerdict::off;
    case RailReason::driven_high:
    case RailReason::floating_high: return RailVerdict::on;
    default: return RailVerdict::unknown;
    }
}

template <class Reader>
constexpr RailReason read_rail_pass(Reader& reader, RailPass& pass) {
    for (std::size_t i = 0; i < pass.py32.size(); ++i) {
        std::uint8_t value = 0;
        if (!reader.read_register(rail_py32_address, rail_py32_registers[i], value)) return RailReason::read_error;
        pass.py32[i] = value;
        ++pass.count;
        if (i == 0 && !rail_version_valid(value)) return RailReason::bad_version;
    }
    for (std::size_t i = 0; i < pass.aw9523.size(); ++i) {
        std::uint8_t value = 0;
        if (!reader.read_register(rail_aw9523_address, rail_aw9523_registers[i], value)) return RailReason::read_error;
        pass.aw9523[i] = value;
        ++pass.count;
    }
    return RailReason::not_run;
}

template <class Reader>
constexpr void read_rail_attempt(Reader& reader, RailReport& report) {
    report.passes = {};
    report.reason = RailReason::not_run;
    for (auto& pass : report.passes) {
        const auto failure = read_rail_pass(reader, pass);
        if (failure != RailReason::not_run) {
            report.reason = failure;
            break;
        }
    }
    if (report.reason == RailReason::not_run) report.reason = classify_rail(report.passes[0], report.passes[1]);
    report.verdict = rail_verdict(report.reason);
}

// Only a missing answer is retried. Unstable or contradictory data is a result, not a glitch.
constexpr bool rail_retryable(RailReason reason) {
    return reason == RailReason::bus_busy || reason == RailReason::read_error || reason == RailReason::bad_version;
}

// One report per object. Call step() until it returns true; it never waits.
class RailProbe {
public:
    RailProbe(SharedBusGate& gate, RailReadBus& bus) noexcept : gate_(gate), bus_(bus) {}
    RailProbe(const RailProbe&) = delete;
    RailProbe& operator=(const RailProbe&) = delete;

    bool step(std::uint32_t now) noexcept {
        if (done_ || (report_.attempts > 0 && now - last_ < rail_retry_ms)) return done_;
        last_ = now;
        ++report_.attempts;
        {
            SharedBusGate::Lease lease(gate_);
            if (lease) {
                read_rail_attempt(bus_, report_);
            } else {
                report_.passes = {};
                report_.reason = RailReason::bus_busy;
                report_.verdict = RailVerdict::unknown;
            }
        }
        done_ = !rail_retryable(report_.reason) || report_.attempts >= rail_max_attempts;
        return done_;
    }

    bool done() const noexcept { return done_; }
    // Final only when done().
    const RailReport& report() const noexcept { return report_; }

private:
    SharedBusGate& gate_;
    RailReadBus& bus_;
    RailReport report_;
    std::uint32_t last_ = 0;
    bool done_ = false;
};

constexpr const char* rail_name(RailVerdict verdict) {
    switch (verdict) {
    case RailVerdict::off: return "off";
    case RailVerdict::on: return "on";
    default: return "unknown";
    }
}

constexpr const char* rail_name(RailReason reason) {
    switch (reason) {
    case RailReason::not_run: return "not_run";
    case RailReason::bus_busy: return "bus_busy";
    case RailReason::read_error: return "read_error";
    case RailReason::bad_version: return "bad_version";
    case RailReason::unstable: return "unstable";
    case RailReason::implausible: return "implausible";
    case RailReason::contradictory: return "contradictory";
    case RailReason::driven_low: return "driven_low";
    case RailReason::floating_low: return "floating_low";
    case RailReason::driven_high: return "driven_high";
    case RailReason::floating_high: return "floating_high";
    }
    return "invalid";
}

using RailText = std::array<char, 160>;

// One line without a newline, always terminated. Bytes follow the register tables; -- was not read.
constexpr RailText rail_text(const RailReport& report) {
    RailText text{};
    std::size_t used = 0;
    const auto put = [&](char value) {
        if (used + 1 < text.size()) text[used++] = value;
    };
    const auto add = [&](const char* value) {
        while (*value) put(*value++);
    };
    const auto hex = [&](std::uint8_t value, bool read) {
        const char* digits = "0123456789ABCDEF";
        put(read ? digits[value >> 4] : '-');
        put(read ? digits[value & 15] : '-');
    };
    add("RAIL ");
    add(rail_name(report.verdict));
    add(" why=");
    add(rail_name(report.reason));
    add(" tries=");
    if (report.attempts >= 100) put(static_cast<char>('0' + report.attempts / 100));
    if (report.attempts >= 10) put(static_cast<char>('0' + report.attempts / 10 % 10));
    put(static_cast<char>('0' + report.attempts % 10));
    for (const auto& pass : report.passes) {
        std::size_t index = 0;
        add(" py=");
        for (const auto value : pass.py32) hex(value, index++ < pass.count);
        add(" aw=");
        for (const auto value : pass.aw9523) hex(value, index++ < pass.count);
    }
    return text;
}
}
