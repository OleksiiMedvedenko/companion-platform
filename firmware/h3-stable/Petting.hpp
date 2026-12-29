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

enum class PetReply : std::uint8_t { push, nuzzle, purr, melt, joy, annoyed, tolerate, ignore };
enum class PetFeeling : std::uint8_t { pleased, enough, annoyed, offended };

// How petting feels. Each petting and a long hold fill a measure, rest empties it. How much
// is too much is drawn anew each time, and is more in a good mood. After being offended
// Companion forgives by itself. The answer is chosen when the hand arrives, never the same
// twice in a row while it is pleased.
class PetTaste {
public:
    static constexpr std::uint32_t calmMs = 90000;    // one petting is forgotten
    static constexpr std::uint32_t missedMs = 600000; // so long without petting: joy
    static constexpr std::uint32_t holdMs = 4000;     // a longer hold gets tiring
    static constexpr int tearful = 20;                // hurt again in such a mood: cries
    static constexpr std::uint32_t sulkMin = 60000, sulkMax = 150000;
    template<class Random>
    void step(std::uint64_t now, bool touching, bool stroked, int mood, Random random) {
        const double passed = begun_ ? static_cast<double>(now - seen_) : 0;
        seen_ = now;
        if (!begun_) { begun_ = true; renew(mood, random); }
        if (feeling_ == PetFeeling::offended && now >= sulkUntil_) {
            level_ = limit_ * .3;
            feeling_ = PetFeeling::pleased;
            sorry_ = true;
        }
        if (!touching) {
            if (open_ && now - last_ >= Petting::apartMs) open_ = false;
            const bool any = level_ > 0;
            level_ -= passed / calmMs;
            if (level_ <= 0) { level_ = 0; if (any) renew(mood, random); }
            judge(now, random);
            return;
        }
        if (!open_) { open_ = true; counted_ = false; since_ = now; choose(now, mood, random); }
        last_ = now;
        if (now - since_ > holdMs) level_ += passed / 8000;
        if (stroked && !counted_) {
            counted_ = true;
            petted_ = now;
            ever_ = true;
            ++level_;
            ++count_;
        }
        judge(now, random);
    }
    PetReply reply() const { return reply_; }
    PetFeeling feeling() const { return feeling_; }
    std::uint32_t count() const { return count_; }
    bool annoyed() const { return reply_ == PetReply::annoyed || reply_ == PetReply::ignore; }
    // For a stroke, and for a finger that only rests.
    studio::Expression fond() const { return fond_; }
    studio::Expression greet() const { return annoyed() || reply_ == PetReply::tolerate ? studio::Expression::skeptical : studio::Expression::happy; }
    // Different every time. Relative to where the head is, gentle under the hand. The first
    // leg of each is big enough to be seen.
    template<class Random>
    HeadPath path(Random random) const {
        const auto about = [&](int value) { return static_cast<int>(value * (.8 + random() * .4)); };
        const int side = random() < .5 ? -1 : 1;
        HeadPath path;
        path.speed = 280; path.relative = path.gentle = true;
        const auto legs = [&](HeadPose a, HeadPose b, HeadPose c, int count) { path.legs = {{a, b, c, {}}}; path.count = count; };
        const auto purr = [&](int least, int more) { path.purrMs = least + static_cast<int>(random() * more); };
        switch (reply_) {
        case PetReply::push: legs({0, about(130)}, {0, about(50)}, {0, about(130)}, 3); purr(800, 600); break;
        case PetReply::nuzzle: legs({side * about(110), about(80)}, {-side * about(110), about(80)}, {0, about(100)}, 3); purr(800, 600); break;
        case PetReply::purr: legs({side * about(80), about(110)}, {}, {}, 1); purr(2500, 1500); break;
        case PetReply::melt: legs({side * about(60), about(120)}, {side * about(130), about(50)}, {}, 2); path.speed = 220; purr(1500, 1000); break;
        case PetReply::joy: legs({side * about(60), about(140)}, {-side * about(60), about(50)}, {0, about(140)}, 3); path.speed = 330; purr(1200, 800); break;
        case PetReply::tolerate: legs({side * about(90), about(30)}, {side * about(50), about(10)}, {}, 2); path.speed = 200; break;
        case PetReply::annoyed: legs({side * about(150), 0}, {side * about(80), 0}, {side * about(150), 0}, 3); path.speed = 330; break;
        case PetReply::ignore: legs({side * about(140), 0}, {}, {}, 1); path.speed = 130; break;
        }
        return path;
    }
private:
    template<class Random>
    void renew(int mood, Random random) {
        limit_ = 2.5 + (mood < 0 ? 0 : mood > 100 ? 100 : mood) / 50.0 + random() * 1.5; // 2.5 to 6 pettings without a break
        spread_ = 1 + random();                                                           // from each feeling to the next
    }
    template<class Random>
    void judge(std::uint64_t now, Random random) {
        if (feeling_ == PetFeeling::offended) return;
        // Calms down a little later than it got angry.
        const double level = level_ + (feeling_ == PetFeeling::pleased ? 0 : .5);
        feeling_ = level < limit_ ? PetFeeling::pleased : level < limit_ + spread_ ? PetFeeling::enough : PetFeeling::annoyed;
        if (level_ < limit_ + 2 * spread_ + 1) return;
        feeling_ = PetFeeling::offended;
        sulkUntil_ = now + sulkMin + static_cast<std::uint32_t>(random() * (sulkMax - sulkMin));
    }
    template<class Random>
    void choose(std::uint64_t now, int mood, Random random) {
        using studio::Expression;
        const auto before = reply_;
        switch (feeling_) {
        case PetFeeling::offended: reply_ = PetReply::ignore; fond_ = mood <= tearful ? Expression::crying : random() < .3 ? Expression::angry : Expression::skeptical; return;
        case PetFeeling::annoyed: reply_ = PetReply::annoyed; fond_ = random() < .35 ? Expression::angry : Expression::skeptical; return;
        case PetFeeling::enough:
            if (random() < .75) { reply_ = PetReply::tolerate; fond_ = Expression::skeptical; return; }
            break; // still likes it once more
        case PetFeeling::pleased: break;
        }
        if (sorry_) { // made up again
            sorry_ = false;
            reply_ = random() < .5 ? PetReply::nuzzle : PetReply::melt;
            fond_ = Expression::shy;
            return;
        }
        const bool missed = !ever_ || now - petted_ >= missedMs;
        do {
            const double pick = random() + (mood - 50) / 400.0;
            reply_ = pick < .15 ? PetReply::melt : pick < .42 ? PetReply::nuzzle : pick < .7 ? PetReply::push : pick < .92 ? PetReply::purr : PetReply::joy;
        } while (reply_ == before);
        if (missed && before != PetReply::joy) reply_ = PetReply::joy;
        // Hearts mostly, always after a long wait, less often in a bad mood. One open eye stays rare.
        const bool hearts = reply_ == PetReply::joy || random() < .45 + mood / 250.0;
        fond_ = hearts ? Expression::affection : reply_ == PetReply::push && random() < .5 ? Expression::wink : Expression::shy;
    }
    std::uint64_t last_ = 0, petted_ = 0, seen_ = 0, since_ = 0, sulkUntil_ = 0;
    std::uint32_t count_ = 0;
    double level_ = 0, limit_ = 4, spread_ = 1.5;
    bool begun_ = false, open_ = false, counted_ = false, ever_ = false, sorry_ = false;
    PetReply reply_ = PetReply::push;
    PetFeeling feeling_ = PetFeeling::pleased;
    studio::Expression fond_ = studio::Expression::affection;
};
}
