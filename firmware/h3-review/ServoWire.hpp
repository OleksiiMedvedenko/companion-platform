#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

// Messages for the two SCS0009 head servos. Only these three requests exist: torque, goal position and one feedback read.
// Servo IDs, limits, modes and stored settings cannot be written from here.
namespace koko::h3 {
enum class Servo : std::uint8_t { yaw = 1, pitch = 2 };

struct ServoFrame {
    std::array<std::uint8_t, 14> bytes{};
    std::size_t size = 0;
};

// One raw step is 0.3125 degrees. Zeros as stored on this unit.
inline constexpr int servo_zero_yaw = 460, servo_zero_pitch = 620, servo_raw_max = 1000;
constexpr int servo_zero(Servo servo) { return servo == Servo::yaw ? servo_zero_yaw : servo_zero_pitch; }
constexpr int servo_raw(Servo servo, int tenths) { return servo_zero(servo) + tenths * 16 / 50; }
constexpr int servo_tenths(Servo servo, int raw) { return (raw - servo_zero(servo)) * 50 / 16; }

namespace servo_detail {
inline constexpr std::uint8_t read = 2, write = 3, torque = 40, goal = 42, present = 56, feedbackBytes = 15;
template<std::size_t N>
constexpr ServoFrame frame(Servo servo, std::uint8_t instruction, const std::uint8_t (&data)[N]) {
    ServoFrame out;
    const auto put = [&](std::uint8_t value) { out.bytes[out.size++] = value; };
    put(0xFF); put(0xFF); put(static_cast<std::uint8_t>(servo)); put(static_cast<std::uint8_t>(N + 2)); put(instruction);
    for (const auto value : data) put(value);
    std::uint8_t sum = 0;
    for (std::size_t i = 2; i < out.size; ++i) sum = static_cast<std::uint8_t>(sum + out.bytes[i]);
    put(static_cast<std::uint8_t>(~sum));
    return out;
}
}

constexpr ServoFrame servo_torque(Servo servo, bool on) {
    return servo_detail::frame(servo, servo_detail::write, {servo_detail::torque, static_cast<std::uint8_t>(on ? 1 : 0)});
}
// False outside the servo's raw range. timeMs is how long the servo may take.
constexpr bool servo_goal(Servo servo, int raw, std::uint16_t timeMs, ServoFrame& out) {
    if (raw < 0 || raw > servo_raw_max || timeMs == 0) return false;
    out = servo_detail::frame(servo, servo_detail::write, {servo_detail::goal,
        static_cast<std::uint8_t>(raw >> 8), static_cast<std::uint8_t>(raw & 0xFF),
        static_cast<std::uint8_t>(timeMs >> 8), static_cast<std::uint8_t>(timeMs & 0xFF), 0, 0});
    return true;
}
constexpr ServoFrame servo_ask(Servo servo) {
    return servo_detail::frame(servo, servo_detail::read, {servo_detail::present, servo_detail::feedbackBytes});
}

// The servo answers every write. error holds its own fault bits, 0 is healthy.
constexpr bool servo_ack(Servo servo, const std::uint8_t* data, std::size_t size, std::uint8_t& error) {
    if (!data || size != 6 || data[0] != 0xFF || data[1] != 0xFF || data[2] != static_cast<std::uint8_t>(servo) ||
        data[3] != 2 || data[5] != static_cast<std::uint8_t>(~(data[2] + data[3] + data[4]))) return false;
    error = data[4];
    return true;
}

struct ServoFeedback {
    int raw = 0, load = 0, current = 0;      // load and current are signed
    std::uint8_t decivolts = 0, celsius = 0, error = 0;
    bool moving = false;
};
inline constexpr std::size_t servo_reply_size = 6 + servo_detail::feedbackBytes;

// Exactly one reply. Wrong servo, length, checksum or position: false.
constexpr bool servo_reply(Servo servo, const std::uint8_t* data, std::size_t size, ServoFeedback& out) {
    if (!data || size != servo_reply_size || data[0] != 0xFF || data[1] != 0xFF ||
        data[2] != static_cast<std::uint8_t>(servo) || data[3] != servo_detail::feedbackBytes + 2) return false;
    std::uint8_t sum = 0;
    for (std::size_t i = 2; i + 1 < size; ++i) sum = static_cast<std::uint8_t>(sum + data[i]);
    if (data[size - 1] != static_cast<std::uint8_t>(~sum)) return false;
    const auto* reg = data + 5; // register 56 onwards
    const auto word = [&](std::size_t at) { return reg[at] << 8 | reg[at + 1]; };
    const auto sign = [](int value, int bit) { return value & 1 << bit ? -(value & ~(1 << bit)) : value; };
    if (word(0) > servo_raw_max) return false;
    out = {word(0), sign(word(4), 10), sign(word(13), 15), reg[6], reg[7], data[4], reg[10] != 0};
    return true;
}
// The answer may follow noise or an echo of the request: take the first valid one.
template<class Match>
constexpr bool servo_find(const std::uint8_t* data, std::size_t size, std::size_t length, Match match) {
    for (std::size_t at = 0; at + length <= size; ++at)
        if (match(data + at, length)) return true;
    return false;
}
}
