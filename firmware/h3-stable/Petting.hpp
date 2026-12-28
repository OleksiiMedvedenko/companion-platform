#pragma once
#include <cstdint>
#include "../KoKoH1/src/StudioPoses.hpp"
#include "../h3-review/HeadMotion.hpp"

namespace koko::h3 {
// One answer to one petting. The servos need a second to wake up, so they get power
// when the hand arrives, before the first stroke.
class Petting {
public:
    enum class Answer : std::uint8_t { none, wake, lift };
    static constexpr std::uint32_t apartMs = 3000; // strokes closer together are one petting
    // ready: the head may move now, or already waits.
    constexpr Answer step(std::uint64_t now, bool touching, bool stroked, bool ready) {
        if (touching) last_ = now;
        else if (now - last_ >= apartMs) answered_ = woken_ = false;
        if (!ready || answered_) return Answer::none;
        if (stroked) { answered_ = true; return Answer::lift; }
        if (!touching || woken_) return Answer::none;
        woken_ = true;
        return Answer::wake;
    }
private:
    std::uint64_t last_ = 0;
    bool answered_ = false, woken_ = false;
};

enum class PetReply : std::uint8_t { push, nuzzle, purr, melt, joy, annoyed };

// What this petting feels like: chosen when the hand arrives, never the same twice in a row.
// The mood of the PC, the time since the last petting and how often it was petted lately decide.
class PetTaste {
public:
    static constexpr std::uint32_t calmMs = 45000;    // one petting is forgotten
    static constexpr std::uint32_t missedMs = 600000; // so long without petting: joy
    template<class Random>
    void step(std::uint64_t now, bool touching, bool stroked, int mood, Random random) {
        while (level_ && now - calmedAt_ >= calmMs) { --level_; calmedAt_ += calmMs; }
        if (!touching) { if (open_ && now - last_ >= Petting::apartMs) open_ = false; return; }
        if (!open_) { open_ = true; counted_ = false; choose(now, mood, random); }
        last_ = now;
        if (!stroked || counted_) return;
        counted_ = true;
        petted_ = now;
        ever_ = true;
        if (!level_) calmedAt_ = now;
        if (level_ < most_) ++level_;
    }
    PetReply reply() const { return reply_; }
    bool annoyed() const { return reply_ == PetReply::annoyed; }
    // For a stroke, and for a finger that only rests.
    studio::Expression fond() const { return fond_; }
    studio::Expression greet() const { return annoyed() ? studio::Expression::skeptical : studio::Expression::happy; }
    // Different every time. Relative to where the head is, gentle under the hand.
    template<class Random>
    HeadPath path(Random random) const {
        const auto about = [&](int value) { return static_cast<int>(value * (.8 + random() * .4)); };
        const int side = random() < .5 ? -1 : 1;
        HeadPath path;
        path.speed = 250; path.relative = path.gentle = true;
        const auto legs = [&](HeadPose a, HeadPose b, HeadPose c, int count) { path.legs = {{a, b, c, {}}}; path.count = count; };
        switch (reply_) {
        case PetReply::push: legs({0, about(120)}, {0, about(60)}, {0, about(120)}, 3); break;
        case PetReply::nuzzle: legs({side * about(60), about(70)}, {-side * about(60), about(70)}, {0, about(90)}, 3); break;
        case PetReply::purr: legs({0, about(70)}, {}, {}, 1); path.purrMs = 2000 + static_cast<int>(random() * 1500); break;
        case PetReply::melt: legs({0, about(100)}, {side * about(60), about(40)}, {}, 2); path.speed = 180; path.purrMs = 1500; break;
        case PetReply::joy: legs({0, about(130)}, {0, about(50)}, {0, about(130)}, 3); path.speed = 300; path.purrMs = 1500; break;
        case PetReply::annoyed: legs({side * about(150), 0}, {side * about(90), 0}, {side * about(150), 0}, 3); path.speed = 300; break;
        }
        return path;
    }
private:
    template<class Random>
    void choose(std::uint64_t now, int mood, Random random) {
        const unsigned patience = 4 + static_cast<unsigned>(mood < 0 ? 0 : mood > 100 ? 100 : mood) / 20; // 4 to 9 pettings
        most_ = patience + 3;
        const bool cross = level_ >= patience || (annoyed() && level_ * 2 > patience);
        using studio::Expression;
        if (cross) {
            fond_ = level_ >= patience + 2 || random() < .3 ? Expression::angry : Expression::skeptical;
            reply_ = PetReply::annoyed;
            return;
        }
        const auto before = reply_;
        const bool missed = !ever_ || now - petted_ >= missedMs;
        do {
            const double pick = random() + (mood - 50) / 400.0;
            reply_ = pick < .2 ? PetReply::melt : pick < .45 ? PetReply::nuzzle : pick < .7 ? PetReply::push : pick < .95 ? PetReply::purr : PetReply::joy;
        } while (reply_ == before);
        if (missed && before != PetReply::joy) reply_ = PetReply::joy;
        // Hearts mostly, always after a long wait, less often in a bad mood.
        const bool hearts = reply_ == PetReply::joy || random() < .45 + mood / 250.0;
        fond_ = hearts ? Expression::affection : reply_ == PetReply::push ? Expression::wink : Expression::shy;
    }
    std::uint64_t last_ = 0, petted_ = 0, calmedAt_ = 0;
    unsigned level_ = 0, most_ = 9;
    bool open_ = false, counted_ = false, ever_ = false;
    PetReply reply_ = PetReply::push;
    studio::Expression fond_ = studio::Expression::affection;
};
}
