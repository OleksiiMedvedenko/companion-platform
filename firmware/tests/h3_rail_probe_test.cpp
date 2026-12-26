#include "../h3-review/RailProbe.hpp"
#include <cassert>
#include <string_view>
#include <type_traits>
#include <utility>

using namespace koko::h3;

// Register model with one optional defect. Matches the reader shape without virtual calls.
struct Model {
    std::uint8_t py32[16]{};
    std::uint8_t aw9523[16]{};
    int fail_at = -1;   // transfer index that fails
    int change_at = -1; // transfer index from which PY32 output bit 0 flips
    int transfers = 0;
    bool unexpected = false;
    constexpr bool read_register(std::uint8_t address, std::uint8_t reg, std::uint8_t& value) {
        const int index = transfers++;
        const bool known = (address == 0x6F && reg >= 0x02 && reg <= 0x0C) ||
                           (address == 0x58 && reg >= 0x02 && reg <= 0x05);
        if (!known) {
            unexpected = true;
            return false;
        }
        if (index == fail_at) return false;
        if (index == change_at) py32[0x05] ^= 1;
        value = address == 0x6F ? py32[reg] : aw9523[reg];
        return true;
    }
};

constexpr Model idle_model() {
    Model model;
    model.py32[0x02] = 0x05;
    model.aw9523[0x02] = 0x05;
    model.aw9523[0x03] = 0x03;
    model.aw9523[0x04] = 0x18;
    model.aw9523[0x05] = 0x0C;
    return model;
}

constexpr RailReport attempt(Model model) {
    RailReport report;
    read_rail_attempt(model, report);
    if (model.unexpected) report.attempts = 99;
    return report;
}

// Pin 0 bits: direction, output, input, pull-up, pull-down.
constexpr RailReason pin0(bool direction, bool output, bool input, bool up, bool down) {
    auto model = idle_model();
    model.py32[0x03] = direction;
    model.py32[0x05] = output;
    model.py32[0x07] = input;
    model.py32[0x09] = up;
    model.py32[0x0B] = down;
    return attempt(model).reason;
}
static_assert(pin0(1, 1, 1, 1, 0) == RailReason::driven_high); // vendor "on"
static_assert(pin0(1, 0, 0, 1, 0) == RailReason::driven_low);
static_assert(pin0(0, 0, 0, 0, 0) == RailReason::floating_low);
static_assert(pin0(0, 1, 0, 0, 1) == RailReason::floating_low);
static_assert(pin0(0, 0, 1, 1, 0) == RailReason::floating_high);

constexpr bool every_pin0_state_is_strict() {
    for (unsigned bits = 0; bits < 32; ++bits) {
        const bool direction = bits & 1, output = bits & 2, input = bits & 4, up = bits & 8, down = bits & 16;
        const auto verdict = rail_verdict(pin0(direction, output, input, up, down));
        const bool conflict = (up && down) || (direction ? output != input : (input ? down : up));
        if (verdict != (conflict ? RailVerdict::unknown : input ? RailVerdict::on : RailVerdict::off)) return false;
    }
    return true;
}
static_assert(every_pin0_state_is_strict());

constexpr bool every_failed_transfer_is_unknown() {
    for (int index = 0; index < 30; ++index) {
        auto model = idle_model();
        model.fail_at = index;
        const auto report = attempt(model);
        if (report.verdict != RailVerdict::unknown || report.reason != RailReason::read_error ||
            report.passes[0].count + report.passes[1].count != index) return false;
    }
    auto model = idle_model();
    model.fail_at = 30;
    const auto report = attempt(model);
    return report.verdict == RailVerdict::off && report.attempts == 0 && report.passes[1].count == 15;
}
static_assert(every_failed_transfer_is_unknown());

constexpr bool bad_data_is_unknown() {
    for (const std::uint8_t version : {0x00, 0xFF}) {
        auto model = idle_model();
        model.py32[0x02] = version;
        const auto report = attempt(model);
        if (report.reason != RailReason::bad_version || report.passes[0].count != 1) return false;
    }
    auto changed = idle_model();
    changed.change_at = 10;
    if (attempt(changed).reason != RailReason::unstable) return false;
    auto stuck = idle_model();
    for (auto& value : stuck.py32) value = 0x04; // pin 0 would look off
    if (attempt(stuck).reason != RailReason::implausible) return false;
    auto floating = idle_model();
    for (auto& value : floating.aw9523) value = 0xFF;
    return attempt(floating).reason == RailReason::implausible &&
           rail_verdict(RailReason::implausible) == RailVerdict::unknown &&
           rail_verdict(RailReason::unstable) == RailVerdict::unknown &&
           rail_verdict(RailReason::bad_version) == RailVerdict::unknown &&
           rail_verdict(RailReason::bus_busy) == RailVerdict::unknown &&
           rail_verdict(RailReason::not_run) == RailVerdict::unknown;
}
static_assert(bad_data_is_unknown());

constexpr bool text_is_one_line() {
    auto report = attempt(idle_model());
    report.attempts = 2;
    const auto good = rail_text(report);
    if (std::string_view(good.data()) !=
        "RAIL off why=floating_low tries=2 py=0500000000000000000000 aw=0503180C"
        " py=0500000000000000000000 aw=0503180C") return false;
    auto model = idle_model();
    model.fail_at = 2;
    report = attempt(model);
    report.attempts = 255;
    const auto bad = rail_text(report);
    if (std::string_view(bad.data()) !=
        "RAIL unknown why=read_error tries=255 py=0500------------------ aw=--------"
        " py=---------------------- aw=--------") return false;
    for (int reason = 0; reason <= static_cast<int>(RailReason::floating_high); ++reason) {
        report.reason = static_cast<RailReason>(reason);
        const auto text = rail_text(report);
        const std::string_view line(text.data());
        // The last field must be complete, so nothing was cut off.
        if (line.size() + 1 >= text.size() || line.substr(line.size() - 12) != " aw=--------" ||
            line.find('\n') != line.npos) return false;
    }
    return true;
}
static_assert(text_is_one_line());

template <class T, class = void>
struct HasWrite : std::false_type {};
template <class T>
struct HasWrite<T, std::void_t<decltype(&T::write)>> : std::true_type {};
template <class T, class = void>
struct HasWriteRegister : std::false_type {};
template <class T>
struct HasWriteRegister<T, std::void_t<decltype(&T::write_register)>> : std::true_type {};
static_assert(!HasWrite<RailReadBus>::value && !HasWriteRegister<RailReadBus>::value);
static_assert(!HasWrite<RailProbe>::value && !HasWriteRegister<RailProbe>::value);

struct FakeBus final : RailReadBus {
    explicit FakeBus(SharedBusGate& owner) : gate(owner) {}
    SharedBusGate& gate;
    Model model = idle_model();
    bool silent = false;
    bool leased = true;
    unsigned calls = 0;
    bool read_register(std::uint8_t address, std::uint8_t reg, std::uint8_t& value) noexcept override {
        SharedBusGate::Lease other(gate);
        leased = leased && !other;
        ++calls;
        return !silent && model.read_register(address, reg, value);
    }
};

void probe_retries_only_missing_answers() {
    SharedBusGate gate;
    FakeBus bus(gate);
    RailProbe probe(gate, bus);
    assert(probe.report().verdict == RailVerdict::unknown && !probe.done() && bus.calls == 0);
    {
        SharedBusGate::Lease other(gate);
        assert(!probe.step(5) && bus.calls == 0);
        assert(probe.report().reason == RailReason::bus_busy);
    }
    bus.silent = true;
    assert(!probe.step(204) && bus.calls == 0);
    assert(!probe.step(205) && bus.calls == 1);
    assert(probe.report().reason == RailReason::read_error);
    bus.silent = false;
    assert(probe.step(405) && probe.done() && bus.calls == 31 && bus.leased);
    assert(probe.report().verdict == RailVerdict::off && probe.report().attempts == 3);
    assert(probe.step(9999) && bus.calls == 31);

    bus.model.py32[0x03] = 1;
    bus.model.py32[0x05] = 1; // driven high but reads low
    RailProbe contradictory(gate, bus);
    assert(contradictory.step(0));
    assert(contradictory.report().verdict == RailVerdict::unknown);
    assert(contradictory.report().reason == RailReason::contradictory && contradictory.report().attempts == 1);
}

void probe_gives_up() {
    SharedBusGate gate;
    FakeBus bus(gate);
    bus.silent = true;
    RailProbe probe(gate, bus);
    std::uint32_t now = 0xFFFFFF00u; // crosses the clock wrap
    for (int i = 0; i < 7; ++i, now += 200) assert(!probe.step(now));
    assert(probe.step(now) && bus.calls == 8);
    assert(probe.step(now + 200) && bus.calls == 8);
    assert(probe.report().verdict == RailVerdict::unknown && probe.report().attempts == 8);
}

int main() {
    assert(every_pin0_state_is_strict());
    assert(every_failed_transfer_is_unknown());
    assert(bad_data_is_unknown());
    assert(text_is_one_line());
    probe_retries_only_missing_answers();
    probe_gives_up();
}
