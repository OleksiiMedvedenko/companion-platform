// Immediate face reaction to touches without the PC.
#include "../h3-stable/LocalReaction.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using koko::h3::LocalReaction;
using Pose = koko::studio::Expression;

struct Rig {
    LocalReaction reaction;
    LocalReaction::Input in;
    std::vector<Pose> shown;
    std::uint64_t now = 0;
    Rig() { in.allowed = true; }
    void run(unsigned ms) {
        for (const auto end = now + ms; now < end; now += 5) {
            reaction.step(now, in, [&](Pose pose) { shown.push_back(pose); });
        }
    }
};
using Poses = std::vector<Pose>;

int main() {
    { // Smile on the first pass, then neutral.
        Rig r; r.in.head = true; r.run(5);
        assert(r.shown == Poses{Pose::happy});
        r.run(300); r.in.head = false; r.run(1400);
        assert(r.shown.size() == 1 && r.reaction.until() > r.now);
        r.run(200); assert((r.shown == Poses{Pose::happy, Pose::neutral}) && r.reaction.until() == 0);
    }
    { // Petting: one smile, one blush, one end, also with a second short stroke.
        Rig r; r.in.head = true; r.run(200); assert(r.shown == Poses{Pose::happy});
        r.in.stroke = true; r.run(5); assert((r.shown == Poses{Pose::happy, Pose::affection}));
        r.run(5000); r.in.head = r.in.stroke = false; r.run(500); r.in.head = true; r.run(200); r.in.head = false; r.run(1600);
        assert((r.shown == Poses{Pose::happy, Pose::affection, Pose::neutral}));
    }
    { // Another day another face: a feeling that changes under the hand shows at once, and an annoyed one does not smile.
        Rig r; r.in.fond = Pose::shy; r.in.head = true; r.run(200); r.in.stroke = true; r.run(100); r.in.fond = Pose::affection; r.run(500);
        assert((r.shown == Poses{Pose::happy, Pose::shy, Pose::affection}));
        r.in.head = r.in.stroke = false; r.run(1600); r.in.greet = Pose::skeptical; r.in.fond = Pose::angry; r.in.head = true; r.run(100);
        r.in.stroke = true; r.run(100);
        assert((r.shown == Poses{Pose::happy, Pose::shy, Pose::affection, Pose::neutral, Pose::skeptical, Pose::angry}));
    }
    { // A resting finger keeps the smile, however long.
        Rig r; r.in.head = true; r.run(9000); assert(r.shown == Poses{Pose::happy});
        r.in.head = false; r.run(1600); assert((r.shown == Poses{Pose::happy, Pose::neutral}));
    }
    { // The LCD only smiles: a long press means Stop or pairing.
        Rig r; r.in.lcd = true; r.run(1900); assert(r.shown == Poses{Pose::happy});
        r.in.allowed = false; r.run(100); assert((r.shown == Poses{Pose::happy, Pose::neutral}));
        // The same press must not start again when reactions return.
        r.in.allowed = true; r.run(1000); assert(r.shown.size() == 2);
        r.in.lcd = false; r.run(100); r.in.lcd = true; r.run(5); assert(r.shown.back() == Pose::happy);
    }
    { // Stop during petting ends it at once and stays silent.
        Rig r; r.in.head = r.in.stroke = true; r.run(1000); r.in.allowed = false; r.run(5);
        assert(r.shown.back() == Pose::neutral && r.reaction.until() == 0);
        const auto count = r.shown.size(); r.run(3000); assert(r.shown.size() == count);
    }
    { // The Host takes over: no pose and no neutral from here.
        Rig r; r.in.head = true; r.run(300); r.in.head = false; r.in.hostBusy = true; r.run(3000);
        assert(r.shown == Poses{Pose::happy} && r.reaction.until() == 0);
        r.in.hostBusy = false; r.run(3000); assert(r.shown.size() == 1);
    }
    std::puts("local reaction");
}
