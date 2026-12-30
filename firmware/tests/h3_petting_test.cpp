// Petting is not predictable: mood, time and how often decide.
#include "../h3-stable/Petting.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <set>
using namespace koko::h3;
using Pose = koko::studio::Expression;

int main() {
    std::uint32_t seed = 11;
    const auto random = [&] { seed = seed * 1664525 + 1013904223; return seed / 4294967296.0; };
    { // Power with the hand, one answer for each stroke, owed while the head is busy, none for a resting finger.
        Petting petting;
        using Answer = Petting::Answer;
        const auto step = [&](std::uint64_t at, bool touch, bool stroke, bool ready, bool allowed = true) { return petting.step(at, touch, stroke, allowed, ready); };
        assert(step(10000, true, false, false) == Answer::none && step(10050, true, false, true) == Answer::wake);
        assert(step(10060, true, false, true) == Answer::none && step(10100, true, true, false) == Answer::none);
        assert(step(10200, true, true, true) == Answer::lift && step(10300, true, true, true) == Answer::none);
        assert(step(12000, false, false, true) == Answer::none && step(12500, true, true, false) == Answer::none);
        assert(step(12600, false, false, false) == Answer::none && step(14000, false, false, true) == Answer::lift && step(14100, false, false, true) == Answer::none);
        petting.missed(); // cut by the hand: again without it, but only once
        assert(step(14200, true, false, true) == Answer::none && step(14300, false, false, true) == Answer::lift);
        petting.missed(); assert(step(14400, false, false, true) == Answer::none);
        assert(step(20000, true, true, false) == Answer::none && step(20100, false, false, false, false) == Answer::none && step(20200, false, false, true) == Answer::none);
        assert(step(30000, true, true, false) == Answer::none && step(35100, false, false, true) == Answer::none);
    }
    std::uint64_t now = 1000;
    // Hand on, stroke, hand off, pause.
    const auto pet = [&](PetTaste& taste, int mood, std::uint32_t pause) {
        for (int i = 0; i < 100; ++i, now += 10) taste.step(now, true, i > 40, mood, random);
        const auto reply = taste.reply();
        for (const auto end = now + pause; now < end; now += 10) taste.step(now, false, false, mood, random);
        assert(taste.reply() == reply);
        return reply;
    };
    { // Now and then: joy first, everything comes up, never twice the same, never annoyed.
        PetTaste taste;
        assert(pet(taste, 50, 10000) == PetReply::joy && taste.fond() == Pose::affection);
        assert(pet(taste, 50, 100000) == PetReply::hearts);
        std::set<PetReply> seen;
        std::multiset<Pose> faces;
        for (int i = 0; i < 400; ++i) {
            const auto reply = pet(taste, 50, 100000);
            assert(reply < PetReply::aside && taste.greet() == Pose::happy && taste.feeling() == PetFeeling::pleased);
            seen.insert(reply); faces.insert(taste.fond());
        }
        assert(seen.size() == 4 && faces.count(Pose::affection) > 200 && faces.count(Pose::shy) > 25 && faces.count(Pose::happy) > 20);
        assert(faces.count(Pose::wink) > 4 && faces.count(Pose::wink) < 40);
        now += 700000;
        assert(pet(taste, 0, 5000) == PetReply::joy); // missed
    }
    // Petted without mercy: pleased, enough, annoyed, offended, and later friends again.
    const auto story = [&](int mood, std::uint32_t pause) {
        PetTaste taste;
        int count = 0, annoyed = 0;
        auto feeling = PetFeeling::pleased;
        while (taste.feeling() != PetFeeling::offended) {
            const bool cross = taste.feeling() == PetFeeling::annoyed;
            const auto reply = pet(taste, mood, pause);
            assert(++count < 40 && (!cross || reply == PetReply::aside || reply == PetReply::angry));
            assert(count > 2 || taste.fond() == Pose::affection);
            assert((taste.fond() == Pose::angry) == (reply == PetReply::angry) && (taste.fond() == Pose::skeptical) == (reply == PetReply::aside));
            assert(taste.feeling() >= feeling);
            feeling = taste.feeling();
            if (!annoyed && cross) annoyed = count;
        }
        assert(annoyed && annoyed < count);
        const auto pets = taste.count();
        assert(pets >= static_cast<std::uint32_t>(count));
        const auto cold = pet(taste, mood, 4000);
        assert(taste.greet() == Pose::offended && taste.count() == pets + 1 && taste.fond() == (cold == PetReply::angry ? Pose::angry : Pose::offended));
        assert((cold == PetReply::angry || (cold == PetReply::ignore && taste.turned(now) && !taste.path(random).count)));
        // Angry first, then only offended, a minute at most, never in tears.
        std::uint64_t angry = 0, hurt = 0;
        while (taste.feeling() == PetFeeling::offended) {
            taste.step(now += 100, false, false, mood, random);
            if (taste.feeling() != PetFeeling::offended) break;
            assert(taste.sulk(now) == Pose::offended || (taste.sulk(now) == Pose::angry && !hurt));
            assert(taste.turned(now) == (taste.sulk(now) == Pose::offended));
            (taste.sulk(now) == Pose::angry ? angry : hurt) += 100;
        }
        assert(angry + hurt <= PetTaste::sulkMax && hurt && angry + hurt >= PetTaste::sulkMin - 10500);
        assert(taste.feeling() == PetFeeling::pleased && !taste.turned(now));
        // Wary, one careful stroke, and only then hearts.
        const auto forgiven = now;
        auto made = pet(taste, mood, 9000);
        assert(made == PetReply::aside && taste.fond() == Pose::skeptical);
        while (made == PetReply::aside) made = pet(taste, mood, 9000);
        assert((made == PetReply::shy && taste.fond() == Pose::shy) || (made == PetReply::smile && taste.fond() == Pose::happy));
        assert(now - forgiven >= PetTaste::waryMin && now - forgiven <= PetTaste::waryMax + 21000);
        return annoyed;
    };
    std::set<int> fast;
    double bad = 0, good = 0;
    for (int i = 0; i < 100; ++i) {
        bad += story(0, 4000); good += story(100, 4000);
        const int normal = story(50, 4000);
        PetTaste rare; // the pace of the owner on 2026-12-29; a short sulk may pass between two strokes
        int slow = 1;
        while (pet(rare, 50, 27000) < PetReply::aside) assert(++slow < 60);
        assert(normal >= 7 && normal <= 12 && slow >= 7 && slow <= 22);
        fast.insert(normal);
    }
    assert(fast.size() >= 3 && good > bad + 100);
    { // A hand that never leaves gets tiring too, a finger for a moment does not.
        PetTaste taste;
        for (int i = 0; i < 9000; ++i, now += 10) taste.step(now, true, i % 50 > 20, 50, random);
        assert(taste.feeling() >= PetFeeling::annoyed);
        PetTaste quick; // short strokes every second and a half
        int strokes = 0;
        while (quick.feeling() < PetFeeling::annoyed) { (void)pet(quick, 50, 500); assert(++strokes < 20); }
        assert(strokes >= 7);
        PetTaste free; // quick strokes in one petting: hearts mostly, no other face twice in a row, no fixed order
        std::set<Pose> after;
        auto last = Pose::neutral;
        for (int i = 0; i < 400; ++i) {
            (void)pet(free, 60, i % 4 ? 600 : 100000);
            if (free.reply() >= PetReply::aside) { last = Pose::neutral; continue; }
            assert(free.fond() == Pose::affection || free.fond() != last);
            if (last == Pose::affection) after.insert(free.fond());
            last = free.fond();
        }
        assert(after.size() == 4);
        PetTaste calm;
        for (int n = 0; n < 40; ++n) {
            for (int i = 0; i < 100; ++i, now += 10) calm.step(now, true, false, 50, random);
            for (int i = 0; i < 400; ++i, now += 10) calm.step(now, false, false, 50, random);
        }
        assert(calm.feeling() == PetFeeling::pleased);
    }
    { // Each face has its own move, small and gentle. Only anger shakes, only the fond ones vibrate.
        PetTaste taste;
        std::set<int> hearts, shy, wink;
        for (int i = 0; i < 1500; ++i) {
            (void)pet(taste, i % 101, i % 3 ? 4000 : 60000);
            const auto path = taste.path(random);
            const auto reply = taste.reply();
            if (reply == PetReply::ignore) { assert(!path.count); continue; }
            assert(path.relative && path.gentle && !path.wait && path.count >= 1 && path.count <= 4 && path.speed <= 350);
            assert((path.shakeMs > 0) == (reply == PetReply::angry) && path.shakeMs <= 900);
            assert((path.buzz > 0) == (reply < PetReply::aside) && path.buzz <= 18 && path.buzzMs <= 1200 && path.bow == (reply == PetReply::shy));
            int up = 0, down = 0, side = 0;
            for (int leg = 0; leg < path.count; ++leg) {
                const auto& to = path.legs[static_cast<unsigned>(leg)];
                up = std::max(up, to.pitch); down = std::min(down, to.pitch); side = std::max(side, std::abs(to.yaw));
            }
            assert(up <= 175 && down >= -75 && side <= 110);
            if (reply <= PetReply::joy) { assert(up >= 100 && path.count >= 2 && !down); if (reply == PetReply::hearts) hearts.insert(path.count); }
            else if (reply == PetReply::shy) { assert(down <= -45 && !up); shy.insert(path.count); }
            else if (reply == PetReply::smile) assert(!up && !down && !side && path.buzz >= 12);
            else if (reply == PetReply::wink) { assert(up <= 70 && !down && !side); wink.insert(up > 0 ? path.count : 0); }
            else assert(side >= 60 && !up && !down && path.count == 1);
        }
        assert((hearts == std::set<int>{2, 4}) && (shy == std::set<int>{2, 4}) && (wink == std::set<int>{0, 2}));
        std::set<bool> left, high;
        for (int i = 0; i < 50; ++i) {
            const auto to = PetTaste::away(random);
            assert(std::abs(to.yaw) >= 450 && idleLimits.contains(to));
            left.insert(to.yaw > 0); high.insert(to.pitch > 160);
        }
        assert(left.size() == 2 && high.size() == 2);
    }
    std::puts("petting");
}
