#pragma once
#include "HeadWatchdog.hpp"

// First look at the servos: power on, torque off, read for three seconds, power
// off. Cannot move the head: HeadReadIo has neither a goal nor torque on.
namespace koko::h3 {
struct ServoReading {
    int first = 0, last = 0, low = 0, high = 0;  // raw position
    int load = 0, current = 0;                   // largest size seen
    int decivoltsLow = 0, decivoltsHigh = 0, celsius = 0;
    std::uint8_t errors = 0;                     // every error bit seen
    unsigned good = 0, missing = 0;
    std::uint32_t limpMs = 0;                    // power on until torque off was confirmed, 0 is never

    constexpr void add(const ServoFeedback& f) {
        const auto size = [](int value) { return value < 0 ? -value : value; };
        if (!good++) { first = low = high = f.raw; decivoltsLow = decivoltsHigh = f.decivolts; }
        last = f.raw;
        if (f.raw < low) low = f.raw;
        if (f.raw > high) high = f.raw;
        if (size(f.load) > load) load = size(f.load);
        if (size(f.current) > current) current = size(f.current);
        if (f.decivolts < decivoltsLow) decivoltsLow = f.decivolts;
        if (f.decivolts > decivoltsHigh) decivoltsHigh = f.decivolts;
        if (f.celsius > celsius) celsius = f.celsius;
        errors |= f.error;
    }
};

enum class ServoResult : std::uint8_t { idle, running, done, stopped, busy, power, silent, heat, late, powerStuck };
constexpr const char* servo_result_name(ServoResult result) {
    constexpr const char* names[]{"idle", "running", "done", "stopped", "busy", "power", "silent", "heat", "late", "power_stuck"};
    return names[static_cast<unsigned>(result)];
}

// Once per boot. One owner task calls step() about every 20 ms.
class ServoReview {
public:
    static constexpr std::uint32_t settleMs = 200, silentMs = 1000, readMs = 3000, lateMs = 100, busyMs = 500, offMs = 500;
    static constexpr int celsiusStop = 55;

    ServoReview(HeadReadIo& io, HeadWatchdog& watchdog) noexcept : io_(io), watchdog_(watchdog) {}
    ServoReview(const ServoReview&) = delete;
    ServoReview& operator=(const ServoReview&) = delete;

    bool begin(std::uint32_t now) noexcept {
        if (result_ != ServoResult::idle) return false;
        result_ = ServoResult::running;
        enter(State::powering, now);
        last_ = now;
        watchdog_.start(now);
        return true;
    }
    // Stop is step(now, false): power goes off in that same call unless the bus is taken.
    void step(std::uint32_t now, bool allowed) noexcept {
        if (state_ == State::off) return;
        const bool late = now - last_ > lateMs;
        last_ = now;
        watchdog_.beat(now);
        if (state_ != State::releasing) {
            if (late || watchdog_.tripped()) release(ServoResult::late, now);
            else if (!allowed) release(ServoResult::stopped, now);
        }
        if (state_ == State::powering) power(now);
        else if (state_ == State::limping) limp(now);
        else if (state_ == State::reading) read(now);
        if (state_ == State::releasing) off(now);
    }
    bool busy() const noexcept { return state_ != State::off; }
    ServoResult result() const noexcept { return result_; }
    const ServoReading& reading(Servo servo) const noexcept { return seen_[servo == Servo::yaw ? 0 : 1]; }

private:
    enum class State : std::uint8_t { off, powering, limping, reading, releasing };
    static constexpr Servo servos[2]{Servo::yaw, Servo::pitch};
    void enter(State state, std::uint32_t now) noexcept { state_ = state; since_ = now; }
    void release(ServoResult result, std::uint32_t now) noexcept { result_ = result; enter(State::releasing, now); }
    void finish() noexcept { io_.line(false); state_ = State::off; watchdog_.finish(); }

    void power(std::uint32_t now) noexcept {
        const auto result = io_.power(true);
        if (result == PowerResult::ok) { io_.line(true); enter(State::limping, now); }
        else if (result == PowerResult::failed) release(ServoResult::power, now);
        else if (now - since_ >= busyMs) { result_ = ServoResult::busy; finish(); } // nothing was switched
    }
    // Asks at once and repeats: how the servos wake up is unknown.
    void limp(std::uint32_t now) noexcept {
        for (int i = 0; i < 2; ++i)
            if (!seen_[i].limpMs && io_.limp(servos[i])) seen_[i].limpMs = now - since_ ? now - since_ : 1;
        if (seen_[0].limpMs && seen_[1].limpMs) { if (now - since_ >= settleMs) enter(State::reading, now); }
        else if (now - since_ >= silentMs) release(ServoResult::silent, now);
    }
    void read(std::uint32_t now) noexcept {
        for (int i = 0; i < 2; ++i) {
            ServoFeedback f;
            if (io_.ask(servos[i], f)) seen_[i].add(f);
            else ++seen_[i].missing;
            if (seen_[i].celsius >= celsiusStop) { release(ServoResult::heat, now); return; }
        }
        if (now - since_ < readMs) return;
        release(seen_[0].good && seen_[1].good ? ServoResult::done : ServoResult::silent, now);
    }
    void off(std::uint32_t now) noexcept {
        if (io_.power(false) == PowerResult::ok) finish();
        else if (now - since_ >= offMs) result_ = ServoResult::powerStuck;
    }

    HeadReadIo& io_;
    HeadWatchdog& watchdog_;
    ServoReading seen_[2]{};
    std::uint32_t since_ = 0, last_ = 0;
    State state_ = State::off;
    ServoResult result_ = ServoResult::idle;
};
}
