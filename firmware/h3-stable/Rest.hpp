#pragma once
#include <cstdint>

namespace koko::h3 {
// Without company KoKo first keeps the head still, then falls asleep. A touch, a photo
// or anything shown by the PC wakes it. Decides only, moves and draws nothing.
class Rest {
public:
    enum class Stage : std::uint8_t { awake, resting, asleep };
    enum class Change : std::uint8_t { none, slept, woke };
    struct Times { std::uint32_t rest, sleep; }; // milliseconds without company
    static constexpr Times usual{15 * 60000, 30 * 60000};
    static constexpr Times trial{120000, 150000}; // a trial lasts ten minutes in all

    // On every loop pass. allowed: not stopped and not pairing.
    constexpr Change step(std::uint64_t now, bool allowed, bool company, Times times = usual) {
        const bool slept = stage_ == Stage::asleep;
        if (!allowed || company) {
            since_ = now;
            stage_ = Stage::awake;
            return slept ? Change::woke : Change::none;
        }
        const auto alone = now - since_;
        stage_ = alone >= times.sleep ? Stage::asleep : alone >= times.rest ? Stage::resting : Stage::awake;
        return !slept && stage_ == Stage::asleep ? Change::slept : Change::none;
    }
    constexpr Stage stage() const { return stage_; }
private:
    std::uint64_t since_ = 0;
    Stage stage_ = Stage::awake;
};
}
