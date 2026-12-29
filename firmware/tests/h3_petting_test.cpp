// Petting is not predictable: mood, time and how often decide.
#include "../h3-stable/Petting.hpp"
#include <cassert>
#include <cstdio>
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
        assert(pet(taste, 50, 100000) == PetReply::joy);
        std::set<PetReply> seen;
        std::multiset<Pose> faces;
        auto before = PetReply::joy;
        for (int i = 0; i < 400; ++i) {
            const auto reply = pet(taste, 50, 100000);
            assert(reply != before && reply < PetReply::annoyed && taste.greet() == Pose::happy && taste.feeling() == PetFeeling::pleased);
            seen.insert(before = reply); faces.insert(taste.fond());
        }
        assert(seen.size() == 5 && faces.count(Pose::affection) > 200 && faces.count(Pose::shy) > 25 && faces.count(Pose::happy) > 20);
        assert(faces.count(Pose::wink) > 4 && faces.count(Pose::wink) < 40);
        if (before == PetReply::joy) (void)pet(taste, 50, 100000);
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
            assert(++count < 40 && (!cross || reply == PetReply::annoyed));
            assert(taste.feeling() >= feeling);
            feeling = taste.feeling();
            if (!annoyed && reply == PetReply::annoyed) annoyed = count;
        }
        assert(annoyed && annoyed < count);
        const auto pets = taste.count();
        assert(pets >= static_cast<std::uint32_t>(count));
        assert(pet(taste, mood, 4000) == PetReply::ignore && taste.greet() == Pose::offended);
        assert(taste.count() == pets + 1 && (taste.fond() == Pose::angry || taste.fond() == Pose::skeptical || taste.fond() == Pose::offended));
        // Angry first, then only offended, a minute at most, never in tears.
        std::uint64_t angry = 0, hurt = 0;
        for (const auto end = now + PetTaste::sulkMax; now < end; now += 100) {
            taste.step(now, false, false, mood, random);
            if (taste.feeling() != PetFeeling::offended) continue;
            assert(taste.sulk(now) == Pose::offended || (taste.sulk(now) == Pose::angry && !hurt));
            (taste.sulk(now) == Pose::angry ? angry : hurt) += 100;
        }
        assert(angry + hurt <= PetTaste::sulkMax && hurt && angry + hurt >= PetTaste::sulkMin - 10500);
        assert(taste.feeling() == PetFeeling::pleased);
        const auto made = pet(taste, mood, 4000);
        assert((made == PetReply::nuzzle || made == PetReply::melt) && (taste.fond() == Pose::shy || taste.fond() == Pose::affection));
        return annoyed;
    };
    std::set<int> fast;
    double bad = 0, good = 0;
    for (int i = 0; i < 100; ++i) {
        bad += story(0, 4000); good += story(100, 4000);
        const int normal = story(50, 4000);
        PetTaste rare; // the pace of the owner on 2026-12-29; a short sulk may pass between two strokes
        int slow = 1;
        while (pet(rare, 50, 27000) < PetReply::annoyed) assert(++slow < 40);
        assert(normal >= 5 && normal <= 9 && slow >= 5 && slow <= 14);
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
        assert(strokes >= 5 && quick.reply() >= PetReply::annoyed);
        PetTaste free; // quick strokes in one petting: hearts mostly, no other face twice in a row, no fixed order
        std::set<Pose> after;
        auto last = Pose::neutral;
        for (int i = 0; i < 400; ++i) {
            (void)pet(free, 60, i % 4 ? 600 : 100000);
            if (free.reply() >= PetReply::annoyed) { last = Pose::neutral; continue; }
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
    { // Every path is small, gentle and starts from where the head is.
        PetTaste taste;
        for (int i = 0; i < 300; ++i) {
            (void)pet(taste, i % 101, i % 3 ? 4000 : 60000);
            const auto path = taste.path(random);
            assert(path.relative && path.gentle && !path.wait && path.count >= 1 && path.count <= 6 && path.speed <= 350 && path.purrMs <= 4000);
            assert(path.legs[0].yaw * path.legs[0].yaw + path.legs[0].pitch * path.legs[0].pitch > 70 * 70); // seen at once
            if (taste.reply() < PetReply::annoyed) assert(path.legs[0].pitch >= 95 && path.count >= 2 && path.legs[1].pitch <= 40); // a nod
            for (int leg = 0; leg < path.count; ++leg)
                assert(path.legs[leg].yaw >= -180 && path.legs[leg].yaw <= 180 && path.legs[leg].pitch >= 0 && path.legs[leg].pitch <= 170);
        }
    }
    std::puts("petting");
}
