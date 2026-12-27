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
    std::puts("rest");
}
