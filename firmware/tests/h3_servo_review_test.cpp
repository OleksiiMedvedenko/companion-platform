// The first servo reading against a fake head. Power must end in every case.
#include "../h3-review/ServoReview.hpp"
#include <cassert>
#include <cstdio>
using namespace koko::h3;

struct Head final : HeadReadIo {
    bool powered = false, open = false, stuck = false, broken = false, silent[2]{};
    int busy = 0, celsius = 30, raw[2]{463, 652}, ready = 0; // ready: calls before the servos wake up
    PowerResult power(bool on) noexcept override {
        if (busy > 0) { --busy; return PowerResult::busy; }
        if (on ? broken : stuck) return PowerResult::failed;
        powered = on;
        return PowerResult::ok;
    }
    void line(bool on) noexcept override { assert(!on || powered); open = on; }
    static int at(Servo servo) { return servo == Servo::yaw ? 0 : 1; }
    bool limp(Servo servo) noexcept override { return powered && open && ready-- <= 0 && !silent[at(servo)]; }
    bool ask(Servo servo, ServoFeedback& out) noexcept override {
        if (!powered || !open || silent[at(servo)]) return false;
        out = {raw[at(servo)], -20, 3, 61, static_cast<std::uint8_t>(celsius), 0, false};
        return true;
    }
};
struct Bench {
    Head head; HeadWatchdog dog; ServoReview review{head, dog};
    std::uint32_t now = UINT32_MAX - 300, spent = 0;
    void step(bool allowed = true) { now += 20; spent += 20; review.step(now, allowed); dog.serve(now, head); }
    ServoResult run() {
        const bool begun = review.begin(now); assert(begun);
        while (review.busy()) { step(); assert(spent < 5000); }
        assert(!head.powered && !head.open);
        return review.result();
    }
};

int main() {
    {
        Bench b; b.head.ready = 6;
        assert(b.run() == ServoResult::done && !b.review.begin(b.now)); // once per boot
        const auto& yaw = b.review.reading(Servo::yaw); const auto& pitch = b.review.reading(Servo::pitch);
        assert(yaw.first == 463 && pitch.last == 652 && yaw.load == 20 && yaw.decivoltsLow == 61 && pitch.celsius == 30);
        assert(yaw.good > 140 && yaw.missing == 0 && yaw.limpMs > 0 && pitch.limpMs > 0);
    }
    for (int at = 0; at < 180; ++at) { // Stop or a lost PC at any moment
        Bench b; b.review.begin(b.now);
        for (int i = 0; i < at; ++i) b.step();
        const bool was = b.review.busy();
        b.step(false);
        assert(!b.head.powered && !b.head.open && !b.review.busy());
        assert(b.review.result() == (was ? ServoResult::stopped : ServoResult::done));
    }
    { Bench b; b.head.silent[1] = true; assert(b.run() == ServoResult::silent && b.review.reading(Servo::yaw).limpMs && !b.review.reading(Servo::pitch).limpMs); }
    { Bench b; b.head.celsius = 55; assert(b.run() == ServoResult::heat); }
    { Bench b; b.head.broken = true; assert(b.run() == ServoResult::power); }
    { Bench b; b.head.busy = 5; assert(b.run() == ServoResult::done); }
    { Bench b; b.head.busy = 1000; assert(b.run() == ServoResult::busy); }
    { // Power that does not go off is retried without end and reported.
        Bench b; b.review.begin(b.now);
        for (int i = 0; i < 20; ++i) b.step();
        b.head.stuck = true;
        for (int i = 0; i < 50; ++i) b.step(false);
        assert(b.review.busy() && b.review.result() == ServoResult::powerStuck && b.head.powered);
        b.head.stuck = false; b.step(false);
        assert(!b.review.busy() && !b.head.powered && b.review.result() == ServoResult::powerStuck);
    }
    { // The reading task hangs: the other task switches power off, the reading does not go on.
        Bench b; b.review.begin(b.now);
        for (int i = 0; i < 20; ++i) b.step();
        assert(b.head.powered);
        for (int i = 0; i < 14; ++i) { b.now += 20; b.dog.serve(b.now, b.head); }
        assert(!b.head.powered);
        b.step(); assert(!b.review.busy() && b.review.result() == ServoResult::late);
    }
    const std::uint8_t noisy[]{0, 0xFF, 0xFF, 1, 4, 3, 40, 0, 0xCF, 0xFF, 0xFF, 1, 2, 0, 0xFC}; // echo, then the answer
    std::uint8_t error = 9;
    const auto match = [&](const std::uint8_t* data, std::size_t size) { return servo_ack(Servo::yaw, data, size, error); };
    assert(servo_find(noisy, sizeof noisy, 6, match) && error == 0 && !servo_find(noisy, sizeof noisy - 1, 6, match));
    std::puts("PASS servo review");
}
