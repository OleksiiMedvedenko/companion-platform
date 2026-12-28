// Nodding off before sleep, and the answer to petting.
#include "../h3-stable/Drowsy.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace koko::h3;
using Nod = Drowsy::Nod;
using Scene = Drowsy::Scene;

int main() {
    std::uint32_t seed = 7;
    const auto random = [&] { seed = seed * 1664525 + 1013904223; return seed / 4294967296.0; };
    { // One hour: the lids never jump, both open wide at times, one eye peeks while the
      // other sleeps, the head nods only now and then and is up again when the eyes are.
        Drowsy drowsy;
        unsigned stirs = 0, sinks = 0, lifts = 0, shuts = 0, opens = 0, lefts = 0, rights = 0;
        Drowsy::Lids before;
        auto scene = Scene::heavy;
        std::uint64_t lifted = 0;
        for (std::uint64_t now = 1000; now < 3601000; now += 20) {
            const auto nod = drowsy.step(now, true, random);
            const auto lids = drowsy.lids(now);
            assert(lids.left >= 0 && lids.left <= 1 && lids.right >= 0 && lids.right <= 1);
            assert(std::abs(lids.left - before.left) < .1 && std::abs(lids.right - before.right) < .1);
            if (nod == Nod::sink) { ++sinks; assert(sinks == lifts + 1 && drowsy.scene() == Scene::shut); }
            if (nod == Nod::stir) { ++stirs; assert(sinks == lifts); }
            if (nod == Nod::lift) { ++lifts; assert(lifts == sinks && (lids.left == 1 || lids.right == 1)); lifted = now; }
            if (lifted && now == lifted + 1600) assert(drowsy.scene() == Scene::open && lids.left < .01 && lids.right < .01);
            if (drowsy.scene() != scene) {
                shuts += scene == Scene::shut;
                opens += scene == Scene::open && before.left == 0 && before.right == 0;
                lefts += scene == Scene::peek && before.left < .11 && before.right == 1;
                rights += scene == Scene::peek && before.right < .11 && before.left == 1;
                scene = drowsy.scene();
            }
            before = lids;
        }
        assert(opens > 60 && lefts > 20 && rights > 20 && shuts > 160);
        assert(stirs > 20 && stirs < opens);
        assert(sinks > 10 && sinks * 3 < shuts); // not all the time
        // Woken up and tired again later: starts from an open face.
        assert(drowsy.step(3601000, false, random) == Nod::none && drowsy.step(3690000, true, random) == Nod::none && drowsy.lids(3690000).left == 0);
    }
    { // Each eye is the open or the sleepy one.
        using namespace koko::studio;
        Animation animation(0, 3);
        const auto frame = animation.sampleFrame(1000);
        const auto same = [](const Contour& a, const Contour& b) {
            for (unsigned i = 0; i < a.size(); ++i) if (std::abs(a[i].x - b[i].x) + std::abs(a[i].y - b[i].y) > 1e-9) return false;
            return true;
        };
        const auto& sleepy = poses[static_cast<unsigned>(Expression::sleepy)];
        const auto draw = [&](Drowsy::Lids lids) { auto face = frame; drowsy_face(face, lids); return face; };
        const auto peek = draw({0, 1}).pose, open = draw({}).pose, shut = draw({1, 1}).pose;
        assert(same(peek.left, frame.pose.left) && same(peek.right, sleepy.right) && !same(peek.right, frame.pose.right));
        assert(same(open.mouth, frame.pose.mouth) && same(shut.left, sleepy.left) && same(shut.mouth, sleepy.mouth));
        assert(draw({1, 1}).expression == Expression::neutral);
    }
    { // Power with the hand, one lift for many strokes, a new one after a break, none for a resting finger.
        Petting petting;
        using Answer = Petting::Answer;
        assert(petting.step(10000, true, false, false) == Answer::none && petting.step(10050, true, false, true) == Answer::wake);
        assert(petting.step(10060, true, false, true) == Answer::none && petting.step(10100, true, true, false) == Answer::none);
        assert(petting.step(10200, true, true, true) == Answer::lift && petting.step(10300, true, true, true) == Answer::none);
        assert(petting.step(12000, false, false, true) == Answer::none && petting.step(12500, true, true, true) == Answer::none);
        assert(petting.step(15600, false, false, true) == Answer::none && petting.step(16000, true, true, true) == Answer::lift);
    }
    std::puts("drowsy");
}
