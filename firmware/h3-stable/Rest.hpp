#pragma once
#include <cstdint>

namespace koko::h3 {
// The head sensor sometimes feels a touch that nobody made (seen 2026-12-28). A short one
// neither wakes Companion nor keeps it awake.
class RealTouch {
public:
    static constexpr std::uint32_t sureMs = 700;
    constexpr void step(std::uint64_t now, bool touching) {
        if (touching && !touching_) since_ = now;
        touching_ = touching;
        sure_ = touching && now - since_ >= sureMs;
    }
    constexpr bool sure() const { return sure_; }
    // What the reactions see: awake every touch, asleep only a sure one.
    constexpr bool felt(bool asleep) const { return asleep ? sure_ : touching_; }
    constexpr std::uint64_t since() const { return since_; }
private:
    std::uint64_t since_ = 0;
    bool touching_ = false, sure_ = false;
};

// The last touches of the head for the USB report: when, how long, what else went on.
class TouchLog {
public:
    struct Entry { std::uint32_t at = 0, ms = 0; bool stroke = false, moving = false; };
    static constexpr unsigned size = 6;
    constexpr void step(std::uint32_t now, bool touching, bool stroked, bool moving) {
        auto& entry = entries_[count_ % size];
        if (touching) {
            if (!open_) { open_ = true; entry = {now, 0, false, false}; }
            entry.stroke = entry.stroke || stroked;
            entry.moving = entry.moving || moving;
        } else if (open_) {
            open_ = false;
            entry.ms = now - entry.at;
            ++count_;
        }
    }
    constexpr unsigned count() const { return count_; }
    constexpr const Entry& last(unsigned back) const { return entries_[(count_ - 1 - back) % size]; } // back < count, size - 1
private:
    Entry entries_[size]{};
    unsigned count_ = 0;
    bool open_ = false;
};

// Without company Companion first gets drowsy, then falls asleep. A touch, a photo
// or anything shown by the PC wakes it. Decides only, moves and draws nothing.
class Rest {
public:
    enum class Stage : std::uint8_t { awake, resting, asleep };
    enum class Change : std::uint8_t { none, slept, woke };
    struct Times { std::uint32_t rest, sleep; }; // milliseconds without company
    static constexpr Times usual{15 * 60000, 30 * 60000};
    static constexpr Times trial{120000, 180000}; // a trial lasts ten minutes in all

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
