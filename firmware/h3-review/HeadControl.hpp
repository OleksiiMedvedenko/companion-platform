#pragma once
#include "HeadMotion.hpp"
#include "MotorPower.hpp"
#include "ServoWire.hpp"
#include <atomic>

// Runs one head move with its protection. PC review only: in no device image.
namespace koko::h3 {
class HeadIo {
public:
    // power() is also called by the watchdog task. Bounded and without retries. False or "failed" for any missing or bad answer.
    virtual PowerResult power(bool on) noexcept = 0;
    virtual bool torque(Servo servo, bool on) noexcept = 0;
    virtual bool goal(Servo servo, int raw, std::uint16_t timeMs) noexcept = 0;
    virtual bool ask(Servo servo, ServoFeedback& out) noexcept = 0;
protected:
    ~HeadIo() = default;
};

enum class HeadFault : std::uint8_t {
    none, power, powerStuck, silent, servo, range, stall, load, heat, voltage, late
};

// PROVISIONAL until task 4.7a shows what the servos report at rest.
struct HeadGuardLimits {
    int celsiusStart = 50, celsiusStop = 55;
    int decivoltsLow = 45, decivoltsHigh = 90;
    int load = 400;                 // of 1000
    int lag = 40, margin = 30;      // tenths of a degree
    int strikes = 3;                // readings in a row, about 60 ms
};

// Judges the readings of one servo. Heat and servo errors count at once, the
// rest must repeat, because one reading may be noise.
class ServoGuard {
public:
    constexpr explicit ServoGuard(HeadGuardLimits limits = {}) : limits_(limits) {}
    constexpr void reset() { silent_ = voltage_ = load_ = lag_ = 0; }
    constexpr HeadFault missing() { return strike(silent_, true) ? HeadFault::silent : HeadFault::none; }
    // wanted and measured are in tenths of a degree.
    constexpr HeadFault check(const ServoFeedback& f, int wanted, int measured) {
        silent_ = 0;
        const auto size = [](int value) { return value < 0 ? -value : value; };
        if (f.error) return HeadFault::servo;
        if (f.celsius >= limits_.celsiusStop) return HeadFault::heat;
        if (strike(voltage_, f.decivolts < limits_.decivoltsLow || f.decivolts > limits_.decivoltsHigh)) return HeadFault::voltage;
        if (strike(load_, size(f.load) >= limits_.load)) return HeadFault::load;
        if (strike(lag_, size(wanted - measured) > limits_.lag)) return HeadFault::stall;
        return HeadFault::none;
    }
    // Before a move there is no second chance: one bad value is enough.
    constexpr HeadFault ready(const ServoFeedback& f) const {
        if (f.error) return HeadFault::servo;
        if (f.celsius >= limits_.celsiusStart) return HeadFault::heat;
        if (f.decivolts < limits_.decivoltsLow || f.decivolts > limits_.decivoltsHigh) return HeadFault::voltage;
        return HeadFault::none;
    }
private:
    constexpr bool strike(int& count, bool bad) const { count = bad ? count + 1 : 0; return count >= limits_.strikes; }
    HeadGuardLimits limits_;
    int silent_ = 0, voltage_ = 0, load_ = 0, lag_ = 0;
};

// Served by another task, so that a stuck motion task cannot leave the motors on.
// Once tripped it keeps switching off until the motion task confirms power off.
class HeadWatchdog {
public:
    static constexpr std::uint32_t limit = 250;
    void start(std::uint32_t now) noexcept { beat_ = now; active_ = true; }
    void beat(std::uint32_t now) noexcept { beat_ = now; }
    void finish() noexcept { active_ = false; }
    bool tripped() const noexcept { return tripped_; }
    // Only for a recover request, while nothing runs.
    bool clear() noexcept { if (active_) return false; tripped_ = false; return true; }
    void serve(std::uint32_t now, HeadIo& io) noexcept {
        if (!active_) return;
        // Read the beat first: a newer beat than now must not look like a huge gap.
        const auto gap = static_cast<std::int32_t>(now - beat_.load());
        if (gap > static_cast<std::int32_t>(limit)) tripped_ = true;
        if (tripped_) (void)io.power(false);
    }
private:
    std::atomic<std::uint32_t> beat_{0};
    std::atomic<bool> active_{false}, tripped_{false};
};

// Power on, look, move, let go, power off. One owner task calls step() about every
// 20 ms. Stop is step(now, false): torque and power go off in that same call.
class HeadControl {
public:
    static constexpr std::uint32_t settleMs = 200, lateMs = 100, busyMs = 500, arriveMs = 500, offMs = 500;
    static constexpr std::uint16_t goalMs = 40;
    static constexpr int arrived = 20; // tenths of a degree

    HeadControl(HeadIo& io, HeadWatchdog& watchdog, HeadLimits limits = {}, HeadGuardLimits guard = {}) noexcept
        : io_(io), watchdog_(watchdog), limits_(limits), margin_(guard.margin), move_(limits), guards_{ServoGuard(guard), ServoGuard(guard)} {}
    HeadControl(const HeadControl&) = delete;
    HeadControl& operator=(const HeadControl&) = delete;

    // One target at a time. Refused while busy or after a fault.
    bool begin(std::uint32_t now, HeadPose target) noexcept {
        if (state_ != State::off || fault_ != HeadFault::none || watchdog_.tripped()) return false;
        target_ = limits_.clamp(target);
        completed_ = false;
        enter(State::powering, now);
        last_ = now;
        watchdog_.start(now);
        return true;
    }

    // allowed: armed, granted, connected and not stopped. Checked before anything else.
    void step(std::uint32_t now, bool allowed) noexcept {
        if (state_ == State::off) return;
        const bool late = now - last_ > lateMs;
        last_ = now;
        watchdog_.beat(now);
        if (state_ != State::releasing) {
            if (watchdog_.tripped() || late) fail(HeadFault::late, now);
            else if (!allowed) release(now);
        }
        switch (state_) {
            case State::powering: power(now); break;
            case State::settling: if (now - since_ >= settleMs) look(now); break;
            case State::moving: follow(now); break;
            default: break;
        }
        if (state_ == State::releasing) let_go(now);
    }

    // After a fault, on an explicit request only. Refused while power may still be on.
    bool recover() noexcept {
        if (state_ != State::off || !watchdog_.clear()) return false;
        fault_ = HeadFault::none;
        return true;
    }
    bool busy() const noexcept { return state_ != State::off; }
    // True only when the head reached the target and power went off again.
    bool completed() const noexcept { return completed_ && state_ == State::off && fault_ == HeadFault::none; }
    HeadFault fault() const noexcept { return fault_; }
    HeadPose pose() const noexcept { return measured_; } // last reading

private:
    enum class State : std::uint8_t { off, powering, settling, moving, releasing };
    static constexpr Servo servos[2]{Servo::yaw, Servo::pitch};
    static constexpr int part(HeadPose pose, int at) { return at == 0 ? pose.yaw : pose.pitch; }

    void enter(State state, std::uint32_t now) noexcept { state_ = state; since_ = now; }
    void release(std::uint32_t now) noexcept {
        (void)move_.stop(now);
        enter(State::releasing, now);
    }
    void fail(HeadFault fault, std::uint32_t now) noexcept {
        if (fault_ == HeadFault::none) fault_ = fault;
        completed_ = false;
        release(now);
    }

    void power(std::uint32_t now) noexcept {
        const auto result = io_.power(true);
        if (result == PowerResult::ok) enter(State::settling, now);
        else if (result == PowerResult::failed) fail(HeadFault::power, now);
        else if (now - since_ >= busyMs) finish(); // the bus was taken and nothing was switched: dropped, not a fault
    }

    // No torque before both positions are known. Holding the present position
    // first means that switching torque on does not move the head.
    void look(std::uint32_t now) noexcept {
        ServoFeedback seen[2];
        for (int i = 0; i < 2; ++i) {
            if (!io_.torque(servos[i], false) || !io_.ask(servos[i], seen[i])) {
                if (const auto bad = guards_[i].missing(); bad != HeadFault::none) fail(bad, now);
                return;
            }
            if (const auto bad = guards_[i].ready(seen[i]); bad != HeadFault::none) { fail(bad, now); return; }
        }
        measured_ = {servo_tenths(Servo::yaw, seen[0].raw), servo_tenths(Servo::pitch, seen[1].raw)};
        if (!limits_.contains(measured_)) { fail(HeadFault::range, now); return; }
        for (int i = 0; i < 2; ++i) {
            guards_[i].reset();
            if (!io_.goal(servos[i], seen[i].raw, goalMs) || !io_.torque(servos[i], true)) { fail(HeadFault::silent, now); return; }
        }
        if (move_.start(now, measured_, target_)) enter(State::moving, now);
        else { completed_ = true; release(now); } // already there
    }

    void follow(std::uint32_t now) noexcept {
        const auto wanted = move_.at(now);
        int seen[2]{measured_.yaw, measured_.pitch};
        bool there = !move_.moving();
        for (int i = 0; i < 2; ++i) {
            ServoFeedback f;
            auto bad = HeadFault::none;
            // The reading belongs to the previous goal, so compare before the new one.
            if (!io_.ask(servos[i], f)) { bad = guards_[i].missing(); there = false; }
            else {
                seen[i] = servo_tenths(servos[i], f.raw);
                bad = guards_[i].check(f, part(wanted, i), seen[i]);
                const int off = part(target_, i) - seen[i];
                there = there && off <= arrived && off >= -arrived;
            }
            if (bad != HeadFault::none) { fail(bad, now); return; }
        }
        measured_ = {seen[0], seen[1]};
        if (outside(measured_)) { fail(HeadFault::range, now); return; }
        if (there) { completed_ = true; release(now); return; }
        if (now - since_ >= move_.duration() + arriveMs) { fail(HeadFault::stall, now); return; }
        for (int i = 0; i < 2; ++i)
            if (!io_.goal(servos[i], servo_raw(servos[i], part(wanted, i)), goalMs))
                if (const auto bad = guards_[i].missing(); bad != HeadFault::none) { fail(bad, now); return; }
    }

    bool outside(HeadPose pose) const noexcept {
        return pose.yaw > limits_.yaw + margin_ || pose.yaw < -limits_.yaw - margin_ ||
            pose.pitch > limits_.pitchHigh + margin_ || pose.pitch < limits_.pitchLow - margin_;
    }

    void finish() noexcept {
        for (auto& guard : guards_) guard.reset();
        state_ = State::off;
        watchdog_.finish();
    }
    // Repeats until power is confirmed off. Never gives up, but reports it.
    void let_go(std::uint32_t now) noexcept {
        for (const auto servo : servos) (void)io_.torque(servo, false);
        if (io_.power(false) == PowerResult::ok) finish();
        else if (now - since_ >= offMs) {
            fault_ = HeadFault::powerStuck;
            completed_ = false;
        }
    }

    HeadIo& io_;
    HeadWatchdog& watchdog_;
    HeadLimits limits_;
    int margin_;
    HeadMove move_;
    ServoGuard guards_[2];
    HeadPose target_{}, measured_{};
    std::uint32_t since_ = 0, last_ = 0;
    State state_ = State::off;
    HeadFault fault_ = HeadFault::none;
    bool completed_ = false;
};
}
