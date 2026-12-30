#pragma once
#include <cstdint>
#include <optional>
#include "../KoKoH1/src/StudioPoses.hpp"
#include "../h3-review/HeadMotion.hpp"

namespace koko::h3 {
// Every stroke gets an answer: one that cannot come now is owed until the head is free. The servos
// need a second to wake up, so they get power when the hand arrives, before the first stroke.
class Petting {
public:
    enum class Answer : std::uint8_t { none, wake, lift };
    static constexpr std::uint32_t apartMs = 3000;  // strokes closer together are one petting
    static constexpr std::uint32_t againMs = 400;   // the hand left and came back: a new stroke
    static constexpr std::uint32_t oweMs = 5000;    // later an answer would only surprise
    // allowed: the head may answer at all. ready: it may move now, or already waits.
    constexpr Answer step(std::uint64_t now, bool touching, bool stroked, bool allowed, bool ready) {
        if (touching) {
            if (now - last_ >= againMs) heard_ = false;
            last_ = now;
        } else if (now - last_ >= apartMs) woken_ = false;
        if (stroked && !heard_) { heard_ = owed_ = true; later_ = retried_ = false; }
        if (!allowed || now - last_ >= oweMs) owed_ = false;
        if (!ready) return Answer::none;
        if (owed_ && !(later_ && touching)) { owed_ = false; return Answer::lift; }
        if (!touching || woken_ || owed_) return Answer::none;
        woken_ = true;
        return Answer::wake;
    }
    // The answer was cut short, mostly by the hand itself: once more when the hand is gone.
    constexpr void missed() {
        if (retried_ || owed_) return;
        retried_ = owed_ = later_ = true;
    }
private:
    std::uint64_t last_ = 0;
    bool heard_ = false, owed_ = false, later_ = false, retried_ = false, woken_ = false;
};

// Each face has its own move. ignore: none, for a head that is already turned away.
enum class PetReply : std::uint8_t { hearts, joy, shy, wink, smile, aside, angry, ignore };
enum class PetFeeling : std::uint8_t { pleased, enough, annoyed, offended };

// How petting feels. Each petting and a long hold fill a measure, rest empties it. How much
// is too much is drawn anew each time, and is more in a good mood. After being offended
// Companion forgives by itself. The first strokes always bring hearts, later the face is chance.
class PetTaste {
public:
    static constexpr std::uint32_t calmMs = 90000;    // one petting is forgotten
    static constexpr std::uint32_t missedMs = 600000; // so long without petting: joy
    static constexpr std::uint32_t freshMs = 180000;  // so long: hearts for sure again
    static constexpr std::uint32_t holdMs = 4000;     // a longer hold gets tiring
    static constexpr std::uint32_t sulkMin = 50000, sulkMax = 90000;
    static constexpr std::uint32_t waryMin = 15000, waryMax = 30000; // after an offence: no fond face yet
    template<class Random>
    void step(std::uint64_t now, bool touching, bool stroked, int mood, Random random) {
        const double passed = begun_ ? static_cast<double>(now - seen_) : 0;
        seen_ = now;
        if (!begun_) { begun_ = true; renew(mood, random); }
        if (feeling_ == PetFeeling::offended && now >= sulkUntil_) {
            level_ = limit_ * .3;
            feeling_ = PetFeeling::pleased;
            sorry_ = true;
            waryUntil_ = now + waryMin + static_cast<std::uint32_t>(random() * (waryMax - waryMin));
        }
        if (!touching) {
            if (open_ && now - last_ >= Petting::apartMs) open_ = false;
            const bool any = level_ > 0;
            level_ -= passed / calmMs;
            if (level_ <= 0) { level_ = 0; if (any) renew(mood, random); }
            judge(now, random);
            return;
        }
        if (now - last_ >= Petting::againMs) fresh_ = true;
        if (!open_) { open_ = true; counted_ = false; since_ = now; choose(now, mood, random); }
        last_ = now;
        if (now - since_ > holdMs) level_ += passed / 8000;
        const bool again = stroked && fresh_ && counted_;
        if (stroked) fresh_ = false;
        if (stroked && !counted_) {
            counted_ = true;
            petted_ = now;
            ever_ = true;
            ++level_;
            ++count_;
        }
        if (again) level_ += .5; // quick strokes tire too
        judge(now, random);
        if (again) choose(now, mood, random); // every stroke its own face and move
    }
    PetReply reply() const { return reply_; }
    PetFeeling feeling() const { return feeling_; }
    std::uint32_t count() const { return count_; }
    // For a stroke, and for a finger that only rests.
    studio::Expression fond() const { return fond_; }
    studio::Expression greet() const { return feeling_ == PetFeeling::offended ? studio::Expression::offended : reply_ >= PetReply::aside ? studio::Expression::skeptical : studio::Expression::happy; }
    // The face between the strokes: angry, then only offended, until it forgives. Petting never makes it cry.
    studio::Expression sulk(std::uint64_t now) const { return now < crossUntil_ ? studio::Expression::angry : studio::Expression::offended; }
    // Offended without anger: the head turns away and stays there.
    bool turned(std::uint64_t now) const { return feeling_ == PetFeeling::offended && now >= crossUntil_; }
    template<class Random>
    static HeadPose away(Random random) {
        const int yaw = 450 + static_cast<int>(random() * 100);
        return {random() < .5 ? -yaw : yaw, 150 + (random() < .5 ? static_cast<int>(random() * 150) : 0)};
    }
    // Different every time. Relative to where the head is, gentle under the hand.
    template<class Random>
    HeadPath path(Random random) const {
        const auto about = [&](int value) { return static_cast<int>(value * (.8 + random() * .4)); };
        const int side = random() < .5 ? -1 : 1;
        HeadPath path;
        path.speed = 280; path.relative = path.gentle = true;
        const auto buzz = [&](int size, int least) { path.buzz = size + static_cast<int>(random() * 5); path.buzzMs = least + static_cast<int>(random() * 400); };
        const auto nods = [&](int least, int most, int sway, int height) {
            path.count = 2 * (least + static_cast<int>(random() * (most - least + 1)));
            for (int i = 0; i < path.count; i += 2) {
                const int way = i / 2 % 2 ? -side : side;
                path.legs[static_cast<unsigned>(i)] = {way * about(sway), about(height)};
                path.legs[static_cast<unsigned>(i + 1)] = {way * about(sway) / 2, height < 0 ? 0 : about(height / 5)};
            }
        };
        switch (reply_) {
        case PetReply::hearts: nods(1, 2, 40, 130); buzz(12, 800); break;
        case PetReply::joy: nods(2, 2, 50, 145); path.speed = 330; buzz(14, 800); break;
        case PetReply::shy: nods(1, 2, 25, -60); path.speed = 160; path.bow = true; buzz(12, 800); break;
        case PetReply::wink: if (random() < .6) { nods(1, 1, 0, 55); path.speed = 200; } buzz(8, 700); break;
        case PetReply::smile: buzz(12, 800); break;
        case PetReply::aside: path.legs[0] = {side * about(90), 0}; path.speed = 200; break;
        case PetReply::angry: path.legs[0] = {side * about(80), 0}; path.speed = 300; path.shakeMs = 500 + static_cast<int>(random() * 400); break;
        case PetReply::ignore: path.count = 0; break;
        }
        return path;
    }
private:
    template<class Random>
    void renew(int mood, Random random) {
        limit_ = 4.5 + (mood < 0 ? 0 : mood > 100 ? 100 : mood) / 50.0 + random() * 1.5; // 4.5 to 8 pettings without a break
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
        const auto sulks = sulkMin + static_cast<std::uint32_t>(random() * (sulkMax - sulkMin));
        sulkUntil_ = now + sulks;
        crossUntil_ = now + static_cast<std::uint32_t>(sulks * (.1 + random() * .2));
    }
    template<class Random>
    void choose(std::uint64_t now, int mood, Random random) {
        using studio::Expression;
        const auto answer = [this](Expression face, PetReply reply) { fond_ = face; reply_ = reply; };
        switch (feeling_) {
        case PetFeeling::offended:
            if (turned(now) && random() < .7) answer(Expression::offended, PetReply::ignore);
            else answer(Expression::angry, PetReply::angry);
            return;
        case PetFeeling::annoyed:
            if (random() < .6) answer(Expression::angry, PetReply::angry);
            else answer(Expression::skeptical, PetReply::aside);
            return;
        case PetFeeling::enough:
            if (random() < .75) { answer(Expression::skeptical, PetReply::aside); return; }
            break; // still likes it once more
        case PetFeeling::pleased: break;
        }
        if (sorry_) { // not friends at once: wary for a while, then one careful stroke, only then hearts
            if (now < waryUntil_) { answer(Expression::skeptical, PetReply::aside); return; }
            sorry_ = false;
            if (random() < .5) answer(Expression::shy, PetReply::shy);
            else answer(Expression::happy, PetReply::smile);
            return;
        }
        if (!ever_ || now - petted_ >= freshMs) hearts_ = 2 + static_cast<int>(random() * 2);
        if (!ever_ || now - petted_ >= missedMs) { answer(Expression::affection, PetReply::joy); if (hearts_) --hearts_; return; }
        // Hearts mostly, less often in a bad mood. Nothing else twice in a row, one open eye stays rare.
        const double other = random();
        auto face = random() < .5 + mood / 300.0 ? Expression::affection
            : other < .2 ? Expression::wink : other < .6 ? Expression::shy : Expression::happy;
        if (face == fond_ || hearts_ > 0) face = Expression::affection;
        if (hearts_) --hearts_;
        answer(face, face == Expression::affection ? PetReply::hearts : face == Expression::wink ? PetReply::wink : face == Expression::shy ? PetReply::shy : PetReply::smile);
    }
    std::uint64_t last_ = 0, petted_ = 0, seen_ = 0, since_ = 0, sulkUntil_ = 0, crossUntil_ = 0, waryUntil_ = 0;
    std::uint32_t count_ = 0;
    int hearts_ = 0; // strokes that surely bring hearts
    double level_ = 0, limit_ = 4, spread_ = 1.5;
    bool begun_ = false, open_ = false, counted_ = false, ever_ = false, sorry_ = false, fresh_ = true;
    PetReply reply_ = PetReply::hearts;
    PetFeeling feeling_ = PetFeeling::pleased;
    studio::Expression fond_ = studio::Expression::affection;
};

// Offended: the head always turns away and stays there. A hand may hold it up, but not call it off.
class TurnAway {
public:
    static constexpr std::uint32_t againMs = 1200;
    static constexpr int near = 60; // tenths of a degree
    // Where to turn now, if at all. free: no move runs, and at is where the head is.
    template<class Random>
    std::optional<HeadPose> step(std::uint64_t now, bool turned, bool free, HeadPose at, Random random) {
        if (!turned) { began_ = pending_ = false; return {}; }
        if (!began_) pending_ = true;
        if (!free) return {};
        if (!began_) {
            began_ = true; next_ = now; to_ = PetTaste::away(random);
            if ((at.yaw > 200 && to_.yaw < 0) || (at.yaw < -200 && to_.yaw > 0)) to_.yaw = -to_.yaw; // already half turned: the same way
        }
        pending_ = at.yaw < to_.yaw - near || at.yaw > to_.yaw + near;
        if (!pending_ || now < next_) return {};
        next_ = now + againMs;
        return to_;
    }
    bool pending() const { return pending_; } // goes before every answer to a stroke
private:
    HeadPose to_{};
    std::uint64_t next_ = 0;
    bool began_ = false, pending_ = false;
};
}
