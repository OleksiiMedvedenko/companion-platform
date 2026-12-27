#include "../h3-review/HeadTouch.hpp"
#include <cassert>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <type_traits>
#include <utility>

using namespace koko::h3;

// Exact vendor sequence, written out independently of the driver table.
constexpr bool setup_table_matches_vendor() {
    constexpr std::uint8_t expected[][2] = {
        {0x0A, 0x00}, {0x0B, 0x00}, {0x0C, 0x00}, {0x0D, 0x00}, {0x0E, 0x00}, {0x0F, 0x00}, {0x09, 0x0F},
        {0x09, 0x07}, {0x08, 0x22}, {0x02, 0x33}, {0x03, 0x33}, {0x04, 0x33}, {0x05, 0x33}, {0x06, 0x33}};
    if (std::size(expected) != head_setup_writes.size()) return false;
    for (std::size_t i = 0; i < head_setup_writes.size(); ++i)
        if (expected[i][0] != head_setup_writes[i].reg || expected[i][1] != head_setup_writes[i].value) return false;
    unsigned allowed = 0;
    for (unsigned reg = 0; reg < 256; ++reg)
        for (const std::uint8_t value : {0x00, 0x01, 0x03, 0x07, 0x0F, 0x22, 0x33, 0xCC, 0xFF})
            allowed += head_write_allowed({static_cast<std::uint8_t>(reg), value});
    return allowed == 14 && !head_write_allowed({0x07, 0x33}) && !head_write_allowed({0x10, 0x00});
}
static_assert(setup_table_matches_vendor());

// Feeds one raw value every 50 ms and keeps the last event.
struct Feed {
    HeadTouchDetector detector{};
    std::uint32_t now = 0;
    unsigned events = 0;
    HeadTouchEvent last{};
    constexpr void hold(std::uint8_t raw, unsigned samples) {
        for (unsigned i = 0; i < samples; ++i, now += 50) events += detector.sample(now, raw, last);
    }
};

constexpr bool one_event_on_release_per_zone() {
    for (std::uint8_t channel = 0; channel < 3; ++channel) {
        Feed feed;
        feed.hold(0, 2);
        feed.hold(static_cast<std::uint8_t>(1 << (channel * 2)), 6);
        if (feed.events != 0) return false;
        feed.hold(0, 1);
        if (feed.events != 0) return false;
        feed.hold(0, 5);
        if (feed.events != 1 || feed.last.zone != channel + 1 || feed.last.held_ms != 300) return false;
    }
    return true;
}
static_assert(one_event_on_release_per_zone());

// Raw 0x01, 0x04 and 0x10 are zones 1, 2 and 3 at the weakest level.
constexpr bool moved_after(std::initializer_list<std::uint8_t> samples) {
    Feed feed;
    feed.hold(0, 2);
    for (const auto raw : samples) feed.hold(raw, 1);
    return feed.detector.moved();
}
static_assert(moved_after({0x10, 0x10, 0x04, 0x04}));       // front to middle
static_assert(moved_after({0x01, 0x05, 0x04, 0x10}));       // back to front, quickly
static_assert(moved_after({0x05, 0x04, 0x01, 0x01}));       // begins between two zones
static_assert(!moved_after({0x10, 0x10, 0x10, 0x10, 0x10}));
static_assert(!moved_after({0x14, 0x18, 0x24, 0x14, 0x18})); // rests on two zones
static_assert(!moved_after({0x10, 0x10, 0x04, 0x10, 0x04})); // one-sample flicker
static_assert(!moved_after({0x15, 0x15, 0x15, 0x15}));       // whole hand

constexpr bool move_ends_with_the_touch() {
    Feed feed;
    feed.hold(0, 2);
    feed.hold(0x10, 2); feed.hold(0x04, 2);
    if (!feed.detector.moved()) return false;
    feed.hold(0, 2);
    if (feed.events != 1 || feed.detector.moved()) return false;
    feed.hold(0, 40);
    feed.hold(0x04, 6);
    return feed.detector.touching() && !feed.detector.moved();
}
static_assert(move_ends_with_the_touch());

constexpr bool strongest_zone_wins() {
    Feed feed;
    feed.hold(0, 2);
    feed.hold(0x01, 2);
    feed.hold(0x31, 4); // zone 1 weak, zone 3 strong
    feed.hold(0, 2);
    if (feed.events != 1 || feed.last.zone != 3) return false;
    feed.hold(0, 40);
    feed.hold(0x05, 4); // equal zones 1 and 2
    feed.hold(0, 2);
    return feed.events == 2 && feed.last.zone == 1;
}
static_assert(strongest_zone_wins());

constexpr bool bounce_is_filtered() {
    Feed feed;
    feed.hold(0, 2);
    for (int i = 0; i < 5; ++i) {
        feed.hold(1, 1);
        feed.hold(0, 1);
    }
    feed.hold(0xC0, 10); // the fourth channel is not a zone
    if (feed.events != 0) return false;
    feed.hold(1, 4);
    feed.hold(0, 1); // single lost sample does not end the touch
    feed.hold(1, 4);
    feed.hold(0, 2);
    return feed.events == 1 && feed.last.held_ms == 450;
}
static_assert(bounce_is_filtered());

constexpr bool touch_at_start_is_ignored() {
    Feed feed;
    feed.hold(3, 300); // longer than the stuck limit
    feed.hold(0, 2);
    if (feed.events != 0) return false;
    feed.hold(3, 2);
    feed.hold(0, 2);
    if (feed.events != 1) return false;
    feed.hold(0, 40);
    feed.hold(3, 4);
    feed.detector.ignore_current_touch();
    feed.hold(3, 4);
    feed.hold(0, 4);
    return feed.events == 1;
}
static_assert(touch_at_start_is_ignored());

constexpr bool stuck_touch_reports_once() {
    Feed feed;
    feed.hold(0, 2);
    feed.hold(0x04, 200); // last sample at 9950 ms
    if (feed.events != 0) return false;
    feed.hold(0x04, 1);
    if (feed.events != 1 || feed.last.zone != 2 || feed.last.held_ms != 10000) return false;
    feed.hold(0x04, 600);
    feed.hold(0, 4);
    if (feed.events != 1) return false;
    feed.hold(0x04, 4);
    feed.hold(0, 2);
    return feed.events == 2 && feed.last.held_ms == 200;
}
static_assert(stuck_touch_reports_once());

constexpr bool rate_limit_drops_and_equality_passes() {
    HeadTouchDetector detector;
    HeadTouchEvent event;
    const auto touch = [&](std::uint32_t report_at) {
        detector.sample(report_at - 200, 0, event);
        detector.sample(report_at - 150, 1, event);
        detector.sample(report_at - 100, 1, event);
        detector.sample(report_at - 50, 0, event);
        return detector.sample(report_at, 0, event);
    };
    detector.sample(0, 0, event);
    detector.sample(50, 0, event);
    if (!touch(1000) || touch(1300) || touch(2999) || detector.dropped() != 2) return false;
    // A dropped touch neither queues nor extends the interval.
    if (!touch(3200) || touch(5199) || !touch(5400)) return false;
    return !touch(7000) && !touch(7399) && detector.dropped() == 5;
}
static_assert(rate_limit_drops_and_equality_passes());

constexpr bool rate_limit_equality() {
    HeadTouchDetector detector;
    HeadTouchEvent event;
    unsigned events = 0;
    for (const std::uint32_t base : {0u, 2000u}) {
        detector.sample(base + 50, 0, event);
        detector.sample(base + 100, 0, event);
        detector.sample(base + 150, 1, event);
        detector.sample(base + 200, 1, event);
        detector.sample(base + 250, 0, event);
        events += detector.sample(base + 300, 0, event);
    }
    return events == 2;
}
static_assert(rate_limit_equality());

constexpr bool sample_gap_voids_open_touch() {
    Feed feed;
    feed.hold(0, 2);
    feed.hold(1, 4);
    feed.now += 451; // 501 ms since the last sample
    feed.hold(1, 4);
    feed.hold(0, 4);
    if (feed.events != 0 || feed.detector.interrupted() != 1) return false;
    feed.hold(1, 4);
    feed.now += 450; // exactly 500 ms is tolerated
    feed.hold(0, 2);
    return feed.events == 1 && feed.last.held_ms == 650 && feed.detector.interrupted() == 1;
}
static_assert(sample_gap_voids_open_touch());

constexpr bool clock_wrap_is_harmless() {
    Feed feed;
    feed.now = 0xFFFFFFFFu - 199;
    feed.hold(0, 2);
    feed.hold(1, 6);
    feed.hold(0, 2);
    return feed.events == 1 && feed.last.held_ms == 300;
}
static_assert(clock_wrap_is_harmless());

constexpr bool backoff_and_fault_are_bounded() {
    HeadTouchHealth health;
    if (!health.due(12345) || health.backing_off(12345)) return false;
    constexpr std::uint32_t delays[] = {100, 200, 400, 800};
    std::uint32_t now = 1000;
    for (const auto delay : delays) {
        health.failed(now);
        if (health.faulted() || health.due(now + delay - 1) || !health.backing_off(now + delay - 1) ||
            !health.due(now + delay)) return false;
        now += delay;
    }
    health.failed(now);
    if (!health.faulted() || health.errors() != 5) return false;
    health.failed(now);
    if (!health.faulted() || health.failures() != 5) return false;
    health.recover();
    if (health.faulted() || !health.due(now)) return false;
    health.failed(now);
    health.read_ok(now);
    return health.failures() == 0 && !health.backing_off(now) && !health.due(now + 49) && health.due(now + 50);
}
static_assert(backoff_and_fault_are_bounded());

struct FakeBus final : HeadTouchBus {
    SharedBusGate* gate = nullptr;
    HeadRegisterWrite log[64]{};
    std::size_t writes = 0;
    unsigned reads = 0;
    std::uint8_t raw = 0;
    int fail_write = -1;
    bool fail_read = false;
    bool leased = true;

private:
    void check_lease() noexcept {
        SharedBusGate::Lease other(*gate);
        leased = leased && !other;
    }
    bool write_register(std::uint8_t reg, std::uint8_t value) noexcept override {
        check_lease();
        if (static_cast<int>(writes) == fail_write) return false;
        log[writes++] = {reg, value};
        return true;
    }
    bool read_register(std::uint8_t reg, std::uint8_t& value) noexcept override {
        check_lease();
        ++reads;
        assert(reg == 0x10);
        value = raw;
        return !fail_read;
    }
};

template <class T, class = void>
struct CanWriteRegister : std::false_type {};
template <class T>
struct CanWriteRegister<T, std::void_t<decltype(std::declval<T&>().write_register(0, 0))>> : std::true_type {};
static_assert(!CanWriteRegister<HeadTouchBus>::value);
static_assert(!std::is_copy_constructible_v<HeadTouch>);

void driver_setup_is_explicit() {
    SharedBusGate gate;
    FakeBus bus;
    bus.gate = &gate;
    HeadTouch head(gate, bus);
    HeadTouchEvent event;
    assert(head.poll(0, event) == HeadTouchStatus::not_ready);
    assert(bus.writes == 0 && bus.reads == 0);
    assert(!bus.write({0x07, 0x33}) && !bus.write({0x09, 0x03}) && bus.writes == 0);
    {
        SharedBusGate::Lease other(gate);
        assert(head.setup(0) == HeadTouchStatus::busy);
    }
    assert(bus.writes == 0 && head.busy_count() == 1 && head.errors() == 0);
    assert(head.setup(0) == HeadTouchStatus::ok && head.ready());
    assert(bus.writes == head_setup_writes.size() && bus.leased);
    for (std::size_t i = 0; i < bus.writes; ++i)
        assert(bus.log[i].reg == head_setup_writes[i].reg && bus.log[i].value == head_setup_writes[i].value);
    assert(head.poll(199, event) == HeadTouchStatus::waiting && bus.reads == 0);
    assert(head.poll(200, event) == HeadTouchStatus::ok && bus.reads == 1);
    assert(head.poll(249, event) == HeadTouchStatus::waiting && bus.reads == 1);
    {
        SharedBusGate::Lease other(gate);
        assert(head.poll(250, event) == HeadTouchStatus::busy && bus.reads == 1);
    }
    assert(head.poll(250, event) == HeadTouchStatus::ok);
    bus.raw = 0x10;
    assert(head.poll(300, event) == HeadTouchStatus::ok);
    assert(head.poll(350, event) == HeadTouchStatus::ok);
    bus.raw = 0;
    assert(head.poll(400, event) == HeadTouchStatus::ok);
    assert(head.poll(450, event) == HeadTouchStatus::touched);
    assert(event.zone == 3 && event.held_ms == 100 && bus.leased);
    assert(bus.writes == head_setup_writes.size());
}

void driver_faults_and_recovers() {
    SharedBusGate gate;
    FakeBus bus;
    bus.gate = &gate;
    HeadTouch head(gate, bus);
    HeadTouchEvent event;
    bus.fail_write = 3;
    assert(head.setup(0) == HeadTouchStatus::bus_error && !head.ready() && bus.writes == 3);
    assert(head.poll(1000, event) == HeadTouchStatus::not_ready);
    bus.fail_write = -1;
    assert(head.setup(99) == HeadTouchStatus::waiting && bus.writes == 3);
    assert(head.setup(100) == HeadTouchStatus::ok);
    bus.fail_read = true;
    // Failures two to five; setup did not clear the first one.
    assert(head.poll(300, event) == HeadTouchStatus::bus_error);
    assert(head.poll(499, event) == HeadTouchStatus::waiting);
    assert(head.poll(500, event) == HeadTouchStatus::bus_error);
    assert(head.poll(900, event) == HeadTouchStatus::bus_error);
    assert(head.poll(1700, event) == HeadTouchStatus::faulted);
    const auto reads = bus.reads;
    const auto writes = bus.writes;
    assert(head.poll(60000, event) == HeadTouchStatus::faulted);
    assert(head.setup(60000) == HeadTouchStatus::faulted);
    assert(bus.reads == reads && bus.writes == writes && head.errors() == 5);
    bus.fail_read = false;
    head.recover();
    assert(!head.faulted() && !head.ready() && bus.writes == writes);
    assert(head.poll(60000, event) == HeadTouchStatus::not_ready);
    assert(head.setup(60000) == HeadTouchStatus::ok);
    assert(head.poll(60200, event) == HeadTouchStatus::ok);
}

int main() {
    assert(setup_table_matches_vendor());
    assert(one_event_on_release_per_zone());
    assert(strongest_zone_wins());
    assert(bounce_is_filtered());
    assert(touch_at_start_is_ignored());
    assert(stuck_touch_reports_once());
    assert(rate_limit_drops_and_equality_passes());
    assert(rate_limit_equality());
    assert(sample_gap_voids_open_touch());
    assert(clock_wrap_is_harmless());
    assert(backoff_and_fault_are_bounded());
    driver_setup_is_explicit();
    driver_faults_and_recovers();
}
