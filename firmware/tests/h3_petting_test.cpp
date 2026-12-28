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
    { // Power with the hand, one lift for many strokes, a new one after a break, none for a resting finger.
        Petting petting;
        using Answer = Petting::Answer;
        assert(petting.step(10000, true, false, false) == Answer::none && petting.step(10050, true, false, true) == Answer::wake);
        assert(petting.step(10060, true, false, true) == Answer::none && petting.step(10100, true, true, false) == Answer::none);
        assert(petting.step(10200, true, true, true) == Answer::lift && petting.step(10300, true, true, true) == Answer::none);
        assert(petting.step(12000, false, false, true) == Answer::none && petting.step(12500, true, true, true) == Answer::none);
        assert(petting.step(15600, false, false, true) == Answer::none && petting.step(16000, true, true, true) == Answer::lift);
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
        assert(pet(taste, 50, 100000) == PetReply::joy && taste.fond() == Pose::affection);
        std::set<PetReply> seen;
        std::set<Pose> faces;
        auto before = PetReply::joy;
        for (int i = 0; i < 200; ++i) {
            const auto reply = pet(taste, 50, 100000);
            assert(reply != before && reply != PetReply::annoyed && taste.greet() == Pose::happy);
            seen.insert(before = reply); faces.insert(taste.fond());
        }
        assert(seen.size() == 5 && faces.size() == 3);
        if (before == PetReply::joy) (void)pet(taste, 50, 100000);
        now += 700000;
        assert(pet(taste, 0, 5000) == PetReply::joy); // missed
    }
    const auto until = [&](int mood) { // pettings without a break until it is enough
        PetTaste taste;
        int count = 1;
        while (pet(taste, mood, 4000) != PetReply::annoyed) assert(++count < 20);
        assert(taste.greet() == Pose::skeptical && (taste.fond() == Pose::skeptical || taste.fond() == Pose::angry));
        assert(pet(taste, mood, 4000) == PetReply::annoyed && pet(taste, mood, 4000) == PetReply::annoyed);
        now += 400000; // left alone for a while
        assert(pet(taste, mood, 4000) != PetReply::annoyed);
        return count;
    };
    const int bad = until(0), good = until(100);
    assert(bad >= 4 && bad <= 6 && good > bad + 2);
    { // Many strokes with one hand are one petting, a resting finger is none.
        PetTaste taste;
        for (int i = 0; i < 6000; ++i, now += 10) taste.step(now, true, i % 50 > 20, 50, random);
        for (int i = 0; i < 1000; ++i, now += 10) taste.step(now, false, false, 50, random);
        for (int n = 0; n < 12; ++n) {
            for (int i = 0; i < 100; ++i, now += 10) taste.step(now, true, false, 50, random);
            for (int i = 0; i < 400; ++i, now += 10) taste.step(now, false, false, 50, random);
        }
        assert(!taste.annoyed());
    }
    { // Every path is small, gentle and starts from where the head is.
        PetTaste taste;
        for (int i = 0; i < 300; ++i) {
            (void)pet(taste, i % 101, i % 3 ? 4000 : 60000);
            const auto path = taste.path(random);
            assert(path.relative && path.gentle && !path.wait && path.count >= 1 && path.count <= 4 && path.speed <= 350 && path.purrMs <= 3500);
            for (int leg = 0; leg < path.count; ++leg)
                assert(path.legs[leg].yaw >= -180 && path.legs[leg].yaw <= 180 && path.legs[leg].pitch >= 0 && path.legs[leg].pitch <= 160);
        }
    }
    std::puts("petting");
}
