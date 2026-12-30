#pragma once
#include <utility>
#include "HeadSteer.hpp"
#include "HeadWatchdog.hpp"
#include "ServoReading.hpp"

// Runs one head move with its protection.
namespace koko::h3 {
class HeadIo : public HeadReadIo {
public:
    virtual bool hold(Servo servo) noexcept = 0; // torque on
    virtual bool goal(Servo servo, int raw, std::uint16_t timeMs) noexcept = 0;
protected:
    ~HeadIo() = default;
};

enum class HeadFault : std::uint8_t {
    none, power, powerStuck, silent, servo, range, stall, load, heat, voltage, late
};
constexpr const char* head_fault_name(HeadFault fault) {
    constexpr const char* names[]{"none", "power", "power_stuck", "silent", "servo", "range", "stall", "load", "heat", "voltage", "late"};
    return names[static_cast<unsigned>(fault)];
}

// PROVISIONAL. In 4.7b2 yaw needed a load of 180 and lagged up to 4.7 degrees at 35 per second.
struct HeadGuardLimits {
    int celsiusStart = 50, celsiusStop = 55;
    int decivoltsLow = 45, decivoltsHigh = 90;
    int load = 400, loadPeak = 650; // of 1000; the vendor treats 650 without motion as blocked
    int lag = 40, margin = 30;      // tenths of a degree
    int lagMs = 100;                // more lag for this much travel at the speed of the move
    int strikes = 3;                // readings in a row, about 60 ms
    int loadStrikes = 15;           // about 300 ms above load: starting from rest may take a short push
};

// Judges the readings of one servo. Heat and servo errors count at once, the
// rest must repeat, because one reading may be noise.
class ServoGuard {
public:
    constexpr explicit ServoGuard(HeadGuardLimits limits = {}) : limits_(limits) {}
    constexpr void reset() { silent_ = voltage_ = load_ = peak_ = lag_ = 0; }
    constexpr HeadFault missing() { return strike(silent_, true) ? HeadFault::silent : HeadFault::none; }
    // wanted and measured are in tenths of a degree.
    constexpr HeadFault check(const ServoFeedback& f, int wanted, int measured, int speed) {
        silent_ = 0;
        const auto size = [](int value) { return value < 0 ? -value : value; };
        if (f.error) return HeadFault::servo;
        if (f.celsius >= limits_.celsiusStop) return HeadFault::heat;
        if (strike(voltage_, f.decivolts < limits_.decivoltsLow || f.decivolts > limits_.decivoltsHigh)) return HeadFault::voltage;
        if (strike(peak_, size(f.load) >= limits_.loadPeak)) return HeadFault::load;
        if (strike(load_, size(f.load) >= limits_.load, limits_.loadStrikes)) return HeadFault::load;
        if (strike(lag_, size(wanted - measured) > limits_.lag + speed * limits_.lagMs / 1000)) return HeadFault::stall;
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
    constexpr bool strike(int& count, bool bad) const { return strike(count, bad, limits_.strikes); }
    static constexpr bool strike(int& count, bool bad, int most) { count = bad ? count + 1 : 0; return count >= most; }
    HeadGuardLimits limits_;
    int silent_ = 0, voltage_ = 0, load_ = 0, peak_ = 0, lag_ = 0;
};

// Something may hold the head for a moment: only stalls in a row, without a finished
// move between them, are a defect. All other faults count at once.
class StallPatience {
public:
    static constexpr int most = 3;
    constexpr HeadFault judge(HeadFault fault) {
        if (fault != HeadFault::stall) return fault;
        if (++stalls_ < most) return HeadFault::none;
        stalls_ = 0;
        return fault;
    }
    constexpr void finished() { stalls_ = 0; }
private:
    int stalls_ = 0;
};

// Power on, look, move, let go, power off. One owner task calls step() about every
// 20 ms. Stop is step(now, false): torque and power go off in that same call.
class HeadDrive {
public:
    static constexpr std::uint32_t wakeMs = 1500, wakingMs = 200, lateMs = 100, busyMs = 500, arriveMs = 500, offMs = 500;
    static constexpr std::uint16_t goalMs = 40, sharpMs = 20; // sharp: a vibration, as the vendor firmware moves
    static constexpr int exact = 5, arrived = 40, waitMs = 2500; // tenths of a degree: ends at once, good enough after arriveMs (friction left 2.6 degrees)

    static constexpr std::uint32_t steerRestMs = 2000; // power stays on this long after the last push
    // Tenths of a degree each way; both need force themselves. The owner sees the shake as anger, not as a vibration.
    static constexpr int shakeSize = 25, shakeSide = 15, shakeLoad = 450;
    static constexpr std::uint32_t shakeHalfMs = 60, buzzHalfMs = 40;
    static constexpr int gentleLoad = 300; // of 1000, for about 60 ms. Free moves needed up to 165

    HeadDrive(HeadIo& io, HeadWatchdog& watchdog, HeadLimits limits = {}, HeadGuardLimits guard = {}) noexcept
        : io_(io), watchdog_(watchdog), limits_(limits), margin_(guard.margin), move_(limits), guards_{ServoGuard(guard), ServoGuard(guard)} {}
    HeadDrive(const HeadDrive&) = delete;
    HeadDrive& operator=(const HeadDrive&) = delete;

    bool begin(std::uint32_t now, HeadPose target, bool keepPitch = false, int speed = 0, bool gentle = false) noexcept {
        HeadPath path = path_to(target, speed);
        path.keepPitch = keepPitch;
        path.gentle = path.relative = gentle;
        return begin(now, path);
    }
    // One path at a time. Refused while busy or after a fault.
    bool begin(std::uint32_t now, const HeadPath& path) noexcept {
        if (state_ != State::off || fault_ != HeadFault::none || watchdog_.tripped() || path.count < 1 || path.count > static_cast<int>(path.legs.size())) return false;
        path_ = path;
        leg_ = 0;
        pressed_ = 0;
        steer_ = HeadSteer(idleLimits);
        if (path.steer) steer_.order(now, 0, 0);
        completed_ = shaking_ = false;
        speed_ = path.steer ? HeadSteer::fastest : path.speed > 0 ? path.speed : limits_.speed;
        seen_[0] = seen_[1] = {};
        wokeMs_ = 0;
        lag_ = 0;
        awake_ = false;
        enter(State::powering, now);
        last_ = now;
        watchdog_.start(now);
        return true;
    }

    // Only for a path that steers. From the task that calls step().
    void steer(std::uint32_t now, int yaw, int pitch) noexcept { if (state_ != State::off && path_.steer) steer_.order(now, yaw, pitch); }

    // Starts a path that waits. Without it power goes off again after waitMs.
    void go() noexcept { path_.wait = false; }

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
            case State::settling: look(now); break;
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
    HeadPose from() const noexcept { return from_; }
    const ServoReading& reading(Servo servo) const noexcept { return seen_[servo == Servo::yaw ? 0 : 1]; }
    std::uint32_t wokeMs() const noexcept { return wokeMs_; } // power on until both servos answered
    int lag() const noexcept { return lag_; }                 // largest, tenths of a degree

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
        if (result == PowerResult::ok) { io_.line(true); enter(State::settling, now); }
        else if (result == PowerResult::failed) fail(HeadFault::power, now);
        else if (now - since_ >= busyMs) finish(); // the bus was taken and nothing was switched: dropped, not a fault
    }

    // No torque before both positions are known. Holding the present position
    // first means that switching torque on does not move the head.
    void look(std::uint32_t now) noexcept {
        ServoFeedback seen[2];
        bool answered = true;
        for (int i = 0; i < 2 && answered; ++i) answered = io_.limp(servos[i]) && io_.ask(servos[i], seen[i]) && seen[i].decivolts;
        if (path_.wait && awake_) {
            if (now - since_ >= waitMs) release(now);
            return;
        }
        if (!answered) {
            awake_ = false;
            if (now - since_ >= wakeMs) fail(HeadFault::silent, now); // they need about 0.84 s after power on
            return;
        }
        // The first answers after waking up are all zeros, also the voltage (4.7b): not awake yet.
        if (!awake_) { awake_ = true; awakeAt_ = now; }
        if (now - awakeAt_ < wakingMs) return;
        for (int i = 0; i < 2; ++i) {
            seen_[i].add(seen[i]);
            if (const auto bad = guards_[i].ready(seen[i]); bad != HeadFault::none) { fail(bad, now); return; }
        }
        measured_ = {servo_tenths(Servo::yaw, seen[0].raw), servo_tenths(Servo::pitch, seen[1].raw)};
        from_ = measured_;
        wokeMs_ = now - since_;
        place();
        if (!limits_.contains(measured_)) { fail(HeadFault::range, now); return; }
        for (int i = 0; i < 2; ++i) {
            guards_[i].reset();
            // One lost answer is not a reason to give up: both messages may be repeated.
            const auto twice = [](auto send) { return send() || send(); };
            if (!twice([&] { return io_.goal(servos[i], seen[i].raw, goalMs); }) || !twice([&] { return io_.hold(servos[i]); })) { fail(HeadFault::silent, now); return; }
        }
        if (path_.steer) { steer_.start(now, measured_); pushedAt_ = now; enter(State::moving, now); return; }
        startedAt_ = now;
        if (next(now, measured_)) return;
        if (path_.buzzMs > 0) { target_ = measured_; enter(State::moving, now); return; }
        completed_ = true; release(now); // already there
    }

    // Turns the legs into positions of the servos.
    void place() noexcept {
        const auto [low, high] = std::pair{idleLimits.pitchLow, idleLimits.pitchHigh};
        int up = 0, down = 0;
        for (const auto& leg : path_.legs) { if (leg.pitch > up) up = leg.pitch; if (leg.pitch < down) down = leg.pitch; }
        if (path_.bow && path_.relative && measured_.pitch + down < low && path_.count < static_cast<int>(path_.legs.size())) {
            const int rise = low - down - measured_.pitch;
            for (int i = path_.count++; i > 0; --i) path_.legs[static_cast<unsigned>(i)] = path_.legs[static_cast<unsigned>(i - 1)];
            path_.legs[0] = {};
            for (auto& leg : path_.legs) leg.pitch += rise;
            up = down = 0;
        }
        // No room that way, for example after a few nods upwards: the other way round, never no move.
        const bool room = (!up || measured_.pitch + up <= high) && (!down || measured_.pitch + down >= low);
        bool side = true; // the same sideways, so that strokes never walk the head out of its range
        for (int i = 0; i < path_.count; ++i) {
            const int yaw = path_.legs[static_cast<unsigned>(i)].yaw, to = measured_.yaw + yaw;
            side = side && !(yaw > 0 && to > idleLimits.yaw) && !(yaw < 0 && to < -idleLimits.yaw);
        }
        for (auto& leg : path_.legs) {
            if (path_.relative) {
                leg = {measured_.yaw + (side ? leg.yaw : -leg.yaw), measured_.pitch + (room ? leg.pitch : -leg.pitch)};
                const int top = measured_.pitch > high ? measured_.pitch : high;
                if (leg.pitch > top) leg.pitch = top;
            }
            if (path_.keepPitch) leg.pitch = measured_.pitch;
            leg = limits_.clamp(leg);
        }
    }
    bool next(std::uint32_t now, HeadPose from) noexcept {
        while (leg_ < path_.count) {
            target_ = path_.legs[static_cast<unsigned>(leg_++)];
            if (move_.start(now, from, target_, speed_)) { enter(State::moving, now); return true; }
        }
        return false;
    }

    void follow(std::uint32_t now) noexcept {
        auto wanted = path_.steer ? steer_.step(now) : move_.at(now);
        const bool buzzing = path_.buzz > 0 && !shaking_ && (move_.moving() || leg_ < path_.count || now - startedAt_ < static_cast<std::uint32_t>(path_.buzzMs));
        if (shaking_) {
            const int way = (now - shookAt_) / shakeHalfMs % 2 ? -1 : 1;
            wanted.pitch += way * shakeSize;
            wanted.yaw += way * shakeSide;
        } else if (buzzing) wanted.pitch += (now - startedAt_) / buzzHalfMs % 2 ? -path_.buzz : path_.buzz;
        const int firm = shaking_ || buzzing ? shakeLoad : gentleLoad;
        int seen[2]{measured_.yaw, measured_.pitch}, resisting = 0;
        bool there = !move_.moving();
        const bool waited = now - since_ >= move_.duration() + arriveMs;
        const int close = waited || path_.buzz ? arrived : exact;
        for (int i = 0; i < 2; ++i) {
            ServoFeedback f;
            auto bad = HeadFault::none;
            // The reading belongs to the previous goal, so compare before the new one.
            if (!io_.ask(servos[i], f)) { bad = guards_[i].missing(); there = false; ++seen_[i].missing; }
            else {
                seen[i] = servo_tenths(servos[i], f.raw);
                seen_[i].add(f);
                const int behind = part(wanted, i) - seen[i];
                if (behind > lag_ || -behind > lag_) lag_ = behind < 0 ? -behind : behind;
                bad = guards_[i].check(f, part(wanted, i), seen[i], speed_);
                if (path_.gentle && (f.load >= firm || -f.load >= firm)) ++resisting;
                const int off = part(target_, i) - seen[i];
                there = there && off <= close && off >= -close;
            }
            if (path_.gentle && (bad == HeadFault::stall || bad == HeadFault::load)) { release(now); return; }
            if (bad != HeadFault::none) { fail(bad, now); return; }
        }
        pressed_ = resisting ? pressed_ + 1 : 0;
        if (pressed_ >= 3) { release(now); return; }
        measured_ = {seen[0], seen[1]};
        if (outside(measured_)) { fail(HeadFault::range, now); return; }
        if (path_.steer) {
            if (!steer_.resting()) pushedAt_ = now;
            else if (now - pushedAt_ >= steerRestMs) { completed_ = true; release(now); return; }
        } else if (shaking_) {
            if (now - shookAt_ >= static_cast<std::uint32_t>(path_.shakeMs)) { completed_ = true; release(now); return; }
        } else if (!move_.moving() && next(now, target_)) return; // no rest between the legs
        else if (!buzzing) {
            if (there && path_.shakeMs > 0) { shaking_ = true; shookAt_ = now; return; }
            if (there) { completed_ = true; release(now); return; }
            if (waited && path_.gentle) { release(now); return; }
            if (waited) { fail(HeadFault::stall, now); return; }
        }
        for (int i = 0; i < 2; ++i)
            if (!io_.goal(servos[i], servo_raw(servos[i], part(wanted, i)), buzzing ? sharpMs : goalMs))
                if (const auto bad = guards_[i].missing(); bad != HeadFault::none) { fail(bad, now); return; }
    }

    bool outside(HeadPose pose) const noexcept {
        return pose.yaw > limits_.yaw + margin_ || pose.yaw < -limits_.yaw - margin_ ||
            pose.pitch > limits_.pitchHigh + margin_ || pose.pitch < limits_.pitchLow - margin_;
    }

    void finish() noexcept {
        for (auto& guard : guards_) guard.reset();
        io_.line(false);
        state_ = State::off;
        watchdog_.finish();
    }
    // Repeats until power is confirmed off. Never gives up, but reports it.
    void let_go(std::uint32_t now) noexcept {
        for (const auto servo : servos) (void)io_.limp(servo);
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
    HeadSteer steer_{};
    ServoGuard guards_[2];
    HeadPath path_{};
    HeadPose target_{}, measured_{}, from_{};
    ServoReading seen_[2]{};
    std::uint32_t since_ = 0, last_ = 0, wokeMs_ = 0, awakeAt_ = 0, pushedAt_ = 0, shookAt_ = 0, startedAt_ = 0;
    int lag_ = 0, speed_ = 0, pressed_ = 0, leg_ = 0;
    State state_ = State::off;
    HeadFault fault_ = HeadFault::none;
    bool completed_ = false, awake_ = false, shaking_ = false;
};
}
