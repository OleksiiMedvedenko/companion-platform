#pragma once
#include <algorithm>
#include <cstdint>
#include "../KoKoH1/src/StudioAnimation.hpp"

namespace koko::h3 {
// Between looking around and sleep: the lids get heavy and fall shut, then one eye peeks
// while the other sleeps, or both open wide, again and again. Now and then the head sinks
// too and comes up with the eyes. Decides only, moves and draws nothing.
class Drowsy {
public:
    enum class Nod : std::uint8_t { none, sink, lift, stir }; // stir: a small look with the open eyes
    enum class Scene : std::uint8_t { heavy, shut, peek, open };
    struct Lids { double left = 0, right = 0; }; // 0 open, 1 asleep
    static constexpr std::uint32_t leadMs = 1100; // the servos need this long to wake up
    static constexpr double stirShare = .6, nodShare = .3; // the first fall always takes the head along

    // On every loop pass. random() returns 0 up to but not including 1.
    template<class Random>
    Nod step(std::uint64_t now, bool active, Random random) {
        if (!active) { active_ = false; return Nod::none; }
        if (!active_) {
            active_ = first_ = true; sunk_ = false;
            from_ = to_ = {};
            enter(Scene::heavy, now, random);
            return Nod::none;
        }
        const auto elapsed = now - since_;
        if (sunk_ && next_ == Scene::open && elapsed + leadMs >= moveMs_ + holdMs_) { sunk_ = false; return Nod::lift; }
        if (!sunk_ && !stirred_ && next_ == Scene::open && elapsed + leadMs >= moveMs_ + holdMs_) {
            stirred_ = true;
            if (random() < stirShare) return Nod::stir;
        }
        if (elapsed < moveMs_ + holdMs_) return Nod::none;
        const bool falling = scene_ == Scene::heavy;
        enter(next_, now, random);
        if (!falling || (!first_ && random() >= nodShare)) return Nod::none;
        first_ = false;
        sunk_ = true;
        return Nod::sink;
    }
    Lids lids(std::uint64_t now) const {
        const auto part = studio::ease(studio::clamp(static_cast<double>(now - since_) / moveMs_));
        return {studio::lerp(from_.left, to_.left, part), studio::lerp(from_.right, to_.right, part)};
    }
    Scene scene() const { return scene_; }
private:
    template<class Random>
    void enter(Scene scene, std::uint64_t now, Random random) {
        from_ = lids(now);
        since_ = now;
        stirred_ = false;
        scene_ = scene;
        const auto time = [&](int move, int least, int most) {
            moveMs_ = static_cast<std::uint32_t>(move);
            holdMs_ = static_cast<std::uint32_t>(least + random() * (most - least));
        };
        switch (scene) {
        case Scene::heavy: to_ = {.55, .65}; next_ = Scene::shut; time(3500, 1000, 4000); break;
        case Scene::shut: to_ = {1, 1}; next_ = random() < .5 ? Scene::peek : Scene::open; time(from_.left < .3 || from_.right < .3 ? 1500 : 4000, 3000, 7000); break;
        case Scene::peek: if (random() < .5) to_ = {.1, 1}; else to_ = {1, .1}; next_ = random() < .7 ? Scene::shut : Scene::open; time(700, 1500, 3500); break;
        case Scene::open: to_ = {}; next_ = Scene::heavy; time(400, 2000, 6000); break;
        }
    }
    bool active_ = false, first_ = false, sunk_ = false, stirred_ = false;
    Scene scene_ = Scene::heavy, next_ = Scene::shut;
    Lids from_{}, to_{};
    std::uint64_t since_ = 0;
    std::uint32_t moveMs_ = 1, holdMs_ = 0;
};
// The half asleep face: each eye on its own, no letters. A shut eye does not blink.
// In place, because a second face on the stack of the main loop left only 416 bytes of it.
inline void drowsy_face(studio::Frame& frame, Drowsy::Lids lids) {
    const auto& shut = studio::poses[static_cast<unsigned>(studio::Expression::sleepy)];
    const auto close = [](studio::Contour& eye, const studio::Contour& to, double part) {
        for (unsigned i = 0; i < eye.size(); ++i) {
            eye[i].x = studio::lerp(eye[i].x, to[i].x, part);
            eye[i].y = studio::lerp(eye[i].y, to[i].y, part);
        }
    };
    close(frame.pose.left, shut.left, lids.left);
    close(frame.pose.right, shut.right, lids.right);
    close(frame.pose.mouth, shut.mouth, (lids.left + lids.right) / 2);
    frame.openness = studio::lerp(frame.openness, 1, std::max(lids.left, lids.right));
}
}
