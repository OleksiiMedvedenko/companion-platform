#include "../device/DisplayWindow.hpp"
#include "../KoKoH1/src/StudioAnimation.hpp"
#include <cassert>
#include <iostream>
using koko::device::DisplayWindow;
using koko::studio::Expression;

int main() {
    DisplayWindow window;
    Expression pose = Expression::neutral;
    assert(!window.offer(100, 90, 1900, 0, Expression::happy));
    window.authorize(0, true);
    auto rejects = [](std::uint64_t now, std::uint64_t anchor, std::uint32_t remaining,
                      std::uint64_t generation, Expression expression) {
        DisplayWindow candidate;
        candidate.authorize(0, true);
        assert(!candidate.offer(now, anchor, remaining, generation, expression));
    };
    rejects(2000, 0, 2000, 0, Expression::happy);
    rejects(100, 101, 1900, 0, Expression::happy);
    rejects(100, 100, 2001, 0, Expression::happy);
    rejects(100, 100, 10, 0, Expression::happy);
    rejects(100, 100, 1900, 1, Expression::happy);
    rejects(100, 100, 1900, 0, Expression::sad);
    window.newSession(); window.authorize(0, true);
    assert(window.offer(100, 0, 1900, 0, Expression::happy));
    assert(!window.offer(101, 0, 1900, 0, Expression::happy));
    assert(!window.visible(101));
    assert(!window.beginFrame(1890, pose));
    for (auto expected : {Expression::happy, Expression::affection, Expression::curious}) {
        window.newSession();
        window.authorize(0, true);
        assert(window.offer(100, 0, 1900, 0, expected));
        assert(window.beginFrame(110, pose) && pose == expected);
        koko::studio::Animation animation(0, 99);
        animation.change(pose, 110);
        unsigned dots = 0;
        koko::studio::draw(animation.sampleFrame(470), [&](double x, double y, double r, std::uint32_t) {
            assert(x >= 0 && x < 320 && y >= 0 && y < 240 && r > 0);
            ++dots;
        });
        assert(dots > 0);
        assert(window.visible(1889));
        assert(!window.visible(1890));
        std::cout << "PASS pose " << static_cast<unsigned>(pose) << " dots=" << dots << '\n';
    }
    window.newSession(); window.authorize(1, true);
    assert(window.offer(100, 0, 1900, 1, Expression::happy));
    window.authorize(2, false);
    assert(!window.beginFrame(101, pose));
    window.authorize(1, true); // stale control fails closed
    assert(!window.offer(110, 0, 1900, 2, Expression::happy));
    window.authorize(3, true);
    assert(window.offer(110, 100, 1900, 3, Expression::happy));
    assert(window.beginFrame(120, pose));
    window.disconnect(); assert(!window.visible(121));
    window.newSession(); window.authorize(0, true);
    assert(window.offer(110, 100, 1900, 0, Expression::happy));
    assert(!window.beginFrame(105, pose));
    std::cout << "PASS disarm, stale generation, anchor, deadline, Stop, disconnect and clock regression\n";
}
