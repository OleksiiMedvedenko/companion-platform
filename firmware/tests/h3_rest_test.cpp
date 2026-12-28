// When KoKo rests, falls asleep and wakes up.
#include "../h3-stable/Rest.hpp"
#include <cassert>
#include <cstdio>
using namespace koko::h3;
using Stage = Rest::Stage;
using Change = Rest::Change;

int main() {
    constexpr std::uint64_t minute = 60000;
    { // Looks around for 15 minutes, drowsy for 15 more, then sleeps until somebody comes.
        Rest rest;
        unsigned slept = 0, woke = 0;
        for (std::uint64_t now = 0; now < 300 * minute; now += 1000) {
            const auto change = rest.step(now, true, false);
            slept += change == Change::slept; woke += change == Change::woke;
            assert(rest.stage() == (now < 15 * minute ? Stage::awake : now < 30 * minute ? Stage::resting : Stage::asleep));
        }
        assert(slept == 1 && woke == 0);
        assert(rest.step(300 * minute, true, true) == Change::woke && rest.stage() == Stage::awake);
        assert(rest.step(300 * minute + 5, true, true) == Change::none);
        assert(rest.step(314 * minute, true, false) == Change::none && rest.stage() == Stage::awake);
        assert(rest.step(316 * minute, true, false) == Change::none && rest.stage() == Stage::resting);
        assert(rest.step(330 * minute + 5, true, false) == Change::slept);
    }
    { // Company while resting: no wake up, the looks just go on.
        Rest rest;
        assert(rest.step(20 * minute, true, false) == Change::none && rest.stage() == Stage::resting);
        assert(rest.step(21 * minute, true, true) == Change::none && rest.stage() == Stage::awake);
        assert(rest.step(35 * minute, true, false) == Change::none && rest.stage() == Stage::awake);
    }
    { // A Stop or pairing also ends the sleep.
        Rest rest;
        assert(rest.step(31 * minute, true, false) == Change::slept);
        assert(rest.step(32 * minute, false, false) == Change::woke && rest.step(99 * minute, false, false) == Change::none && rest.stage() == Stage::awake);
    }
    { // The short times of a trial.
        Rest rest;
        assert(rest.step(119999, true, false, Rest::trial) == Change::none && rest.stage() == Stage::awake);
        assert(rest.step(120000, true, false, Rest::trial) == Change::none && rest.stage() == Stage::resting);
        assert(rest.step(180000, true, false, Rest::trial) == Change::slept);
    }
    { // A short touch reaches the awake robot only. A long one is sure.
        RealTouch touch;
        touch.step(1000, true); touch.step(1699, true);
        assert(touch.felt(false) && !touch.felt(true) && !touch.sure());
        touch.step(1700, true); assert(touch.felt(true) && touch.sure());
        touch.step(1710, false); assert(!touch.felt(false) && !touch.sure());
        touch.step(1720, true); assert(!touch.sure());
    }
    { // Newest first, only the last ones stay.
        TouchLog log;
        for (std::uint32_t i = 1; i <= 9; ++i) {
            log.step(i * 1000, true, false, false); log.step(i * 1000 + 50, true, i == 9, i == 8); log.step(i * 1000 + 100 + i, false, false, true);
        }
        assert(log.count() == 9 && log.last(0).at == 9000 && log.last(0).ms == 109 && log.last(0).stroke && !log.last(0).moving);
        assert(log.last(1).moving && log.last(4).at == 5000);
    }
    std::puts("rest");
}
