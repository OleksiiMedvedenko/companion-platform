// Servo messages and the motor power switch over fakes.
#include "../h3-review/MotorPower.hpp"
#include "../h3-review/ServoWire.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace koko::h3;
using Bytes = std::vector<std::uint8_t>;

static Bytes bytes(const ServoFrame& frame) { return {frame.bytes.begin(), frame.bytes.begin() + frame.size}; }

struct Expander final : MotorPowerBus {
    // Other pins hold a pattern that must survive.
    std::array<std::uint8_t, 0x20> reg{};
    std::vector<std::pair<std::uint8_t, std::uint8_t>> writes;
    int failAt = -1, calls = 0, stale = 0, late = 0, frozen = -1; // late: reads that still show the old value after a write
    std::uint8_t old = 0, oldAt = 0; int pauses = 0;
    void pause() noexcept override { ++pauses; }
    bool stuckHigh = false, dead = false, blind = false; // blind: the input register never follows
    Expander() { reg[0x03] = 0x20; reg[0x05] = 0xA4; reg[0x07] = 0x10; reg[0x09] = 0x22; reg[0x0B] = 0x41; }
    bool fail() { return dead || calls++ == failAt; }
    bool read_register(std::uint8_t address, std::uint8_t at, std::uint8_t& value) noexcept override {
        assert(address == rail_py32_address);
        if (fail()) return false;
        if (at == 0x07) reg[7] = static_cast<std::uint8_t>((reg[7] & ~1) | (powered() && !blind ? 1 : 0));
        if (late > 0 && at == oldAt) { --late; value = old; return true; }
        value = reg[at];
        return true;
    }
    bool write_register(std::uint8_t at, std::uint8_t value) noexcept override {
        assert(at == 0x03 || at == 0x05 || at == 0x09 || at == 0x0B);
        if (fail()) return false;
        assert(((reg[at] ^ value) & ~1) == 0); // only pin 0
        if (at == frozen) return true;
        old = reg[at]; oldAt = at; late = stale;
        reg[at] = value;
        writes.push_back({at, value});
        return true;
    }
    bool powered() const { return stuckHigh || (reg[3] & 1 ? reg[5] & 1 : reg[9] & 1); }
};

int main() {
    // Known frames of the vendor protocol.
    assert((bytes(servo_torque(Servo::yaw, false)) == Bytes{0xFF, 0xFF, 1, 4, 3, 40, 0, 0xCF}));
    assert((bytes(servo_ask(Servo::pitch)) == Bytes{0xFF, 0xFF, 2, 4, 2, 56, 15, 0xB0}));
    ServoFrame goal;
    assert(servo_goal(Servo::pitch, 620, 20, goal));
    assert((bytes(goal) == Bytes{0xFF, 0xFF, 2, 9, 3, 42, 0x02, 0x6C, 0, 20, 0, 0, 0x45}));
    assert(!servo_goal(Servo::yaw, -1, 20, goal) && !servo_goal(Servo::yaw, 1001, 20, goal) && !servo_goal(Servo::yaw, 460, 0, goal));
    assert(servo_raw(Servo::yaw, 150) == 508 && servo_raw(Servo::yaw, -150) == 412 && servo_tenths(Servo::pitch, 652) == 100);

    Bytes reply{0xFF, 0xFF, 2, 17, 0, 0x02, 0x8C, 0, 0, 0x04, 0x32, 74, 31, 0, 0, 1, 0, 0, 0x80, 0x0A, 0};
    const auto seal = [](Bytes& b) { std::uint8_t s = 0; for (std::size_t i = 2; i + 1 < b.size(); ++i) s = static_cast<std::uint8_t>(s + b[i]); b.back() = static_cast<std::uint8_t>(~s); };
    seal(reply);
    ServoFeedback got;
    assert(reply.size() == servo_reply_size && servo_reply(Servo::pitch, reply.data(), reply.size(), got));
    assert(got.raw == 652 && got.load == -50 && got.current == -10 && got.decivolts == 74 && got.celsius == 31 && got.moving && got.error == 0);
    assert(!servo_reply(Servo::yaw, reply.data(), reply.size(), got) && !servo_reply(Servo::pitch, reply.data(), reply.size() - 1, got));
    for (std::size_t i = 0; i < reply.size(); ++i) { auto bad = reply; bad[i] ^= 0x10; assert(!servo_reply(Servo::pitch, bad.data(), bad.size(), got)); }
    auto far = reply; far[5] = 0x7F; seal(far); assert(!servo_reply(Servo::pitch, far.data(), far.size(), got));
    std::uint8_t error = 0;
    Bytes ack{0xFF, 0xFF, 1, 2, 0x20, 0xDC};
    assert(servo_ack(Servo::yaw, ack.data(), ack.size(), error) && error == 0x20 && !servo_ack(Servo::pitch, ack.data(), ack.size(), error));

    SharedBusGate gate;
    { // On and off, other pins untouched, power only at the last write.
        Expander io; MotorPower power(gate, io);
        assert(!io.powered() && power.on() == PowerResult::ok && io.powered());
        assert((io.writes.back() == std::pair<std::uint8_t, std::uint8_t>{0x05, 0xA5}));
        assert(power.off() == PowerResult::ok && !io.powered());
        assert(io.reg[5] == 0xA4 && (io.reg[3] & ~1) == 0x20 && (io.reg[9] & ~1) == 0x22 && (io.reg[0x0B] & ~1) == 0x40);
    }
    // One failed transfer anywhere while switching on: one retry is enough, or power is off again.
    for (int at = 0;; ++at) {
        Expander io; io.failAt = at; MotorPower power(gate, io);
        const auto result = power.on();
        if (io.calls <= at) { assert(result == PowerResult::ok); assert(at > 10); break; }
        assert(result == PowerResult::ok ? io.powered() : !io.powered());
        assert(result == PowerResult::ok || power.trace().reg);
    }
    // One failed transfer while switching off: a retry always ends it.
    for (int at = 0; at < 12; ++at) {
        Expander io; MotorPower power(gate, io);
        assert(power.on() == PowerResult::ok);
        io.failAt = at; io.calls = 0;
        assert(power.off() == PowerResult::ok || power.off() == PowerResult::ok);
        assert(!io.powered());
    }
    { // A pin that stays high and a silent expander are reported.
        Expander io; MotorPower power(gate, io);
        io.stuckHigh = true; assert(power.off() == PowerResult::failed);
        io.stuckHigh = false; io.dead = true; assert(power.off() == PowerResult::failed && power.on() == PowerResult::failed);
    }
    { // The chip shows a write only after a while.
        Expander io; io.stale = 2; MotorPower power(gate, io);
        assert(power.on() == PowerResult::ok && io.powered() && power.trace().slowest == 2 && io.pauses > 0);
        assert(power.off() == PowerResult::ok && !io.powered());
    }
    { // An input register that never follows does not stop the start, it is only noted.
        Expander io; io.blind = true; MotorPower power(gate, io);
        assert(power.on() == PowerResult::ok && !power.trace().level && (power.trace().after[1] & 1));
        assert(power.off() == PowerResult::ok);
    }
    { // A register that never takes the value: which one is reported, power is off.
        Expander io; io.frozen = 0x03; MotorPower power(gate, io);
        assert(power.on() == PowerResult::failed && !(io.reg[5] & 1) && power.trace().reg == 0x03 && power.trace().wanted == 1);
    }
    { // A busy bus changes nothing.
        Expander io; MotorPower power(gate, io); SharedBusGate::Lease camera(gate);
        assert(power.on() == PowerResult::busy && power.off() == PowerResult::busy && io.calls == 0);
    }
    std::puts("motor io");
}
