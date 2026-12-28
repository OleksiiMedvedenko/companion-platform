#pragma once
#include <array>
#include <cstdint>
#include "DisplayWindow.hpp"

namespace koko::device {
using Uuid = std::array<std::uint8_t, 16>;
struct ControlSnapshot {
    std::uint32_t revision;
    std::uint64_t generation;
    bool armed, stopped, muted;
};
// How the face is drawn. Not an expression.
struct Look { std::uint32_t color = studio::defaultColor; bool soft = false; };
struct SceneSnapshot {
    std::uint32_t revision = 0, holdMs = 0;
    std::uint64_t generation = 0;
    Look look{};
    bool talking = false;
    studio::Expression pose = studio::Expression::neutral;
    int mood = 50, stickYaw = 0, stickPitch = 0; // the stick in percent, positive is the own left and up
};
enum class OfferResult { accepted, expired, duplicate, rejected, closed };

// Typed session core. Network authentication, canonical JSON/hash validation,
// frame direction, actual screen submission and ACK emission belong to adapters.
// Every time argument is from the same 64-bit local monotonic clock.
class SessionWindow {
public:
    static constexpr std::uint64_t responseMs = 2000, leaseMs = 6000;
    static constexpr std::size_t commandLimit = 256;

    bool start(bool authenticated, Uuid device, Uuid boot, std::uint64_t now) {
        close();
        if (!authenticated || device == Uuid{} || boot == Uuid{}) return false;
        device_ = device; boot_ = boot; lastNow_ = phaseSince_ = now;
        stage_ = Stage::hello; outgoing_ = 1; incoming_ = 0;
        return true;
    }

    bool welcome(Uuid session, Uuid device, Uuid boot, Uuid host, std::uint32_t seq, std::uint64_t now) {
        if (!tick(now) || stage_ != Stage::hello || seq != 1 || session == Uuid{} ||
            session == previous_ || device != device_ || boot != boot_ || host == Uuid{}) return fail();
        previous_ = session_ = session; incoming_ = 1;
        stage_ = Stage::ready; phaseSince_ = now;
        return true;
    }

    // Called before writing the heartbeat; failed writes MUST close the session.
    std::uint32_t heartbeat(std::uint64_t now) {
        if (!ready(now) || waiting_) return 0;
        auto seq = outbound(now);
        if (!seq) return 0;
        waiting_ = true; pendingAnchor_ = seq; pendingSent_ = now;
        return seq;
    }

    bool echo(Uuid session, std::uint32_t seq, std::uint32_t anchorSeq, std::uint64_t now) {
        if (!admit(session, seq, now) || !waiting_ || anchorSeq != pendingAnchor_) return fail();
        waiting_ = false; hasLease_ = true; anchor_ = anchorSeq; sent_ = pendingSent_;
        return true;
    }

    bool control(Uuid session, std::uint32_t seq, ControlSnapshot value, std::uint64_t now) {
        if (!admit(session, seq, now) || controlRevision_ == UINT32_MAX ||
            value.revision != controlRevision_ + 1 || value.generation > DisplayWindow::maxGeneration ||
            value.generation < generation_ || value.armed == value.stopped ||
            (value.armed && !hasLease_)) return fail();
        controlRevision_ = value.revision; generation_ = value.generation;
        armed_ = value.armed; muted_ = value.muted;
        display_.authorize(generation_, armed_);
        return true;
    }

    bool scene(Uuid session, std::uint32_t seq, std::uint32_t revision, std::uint64_t now) {
        if (!admit(session, seq, now) || sceneRevision_ == UINT32_MAX || revision != sceneRevision_ + 1) return fail();
        sceneRevision_ = revision;
        return true;
    }

    OfferResult reaction(Uuid session, std::uint32_t seq, Uuid command, Uuid correlation,
                         std::uint32_t anchor, std::uint32_t remaining, std::uint64_t generation,
                         studio::Expression pose, std::uint64_t now, bool longExpression = false) {
        const auto ttl = longExpression ? 5000u : 2000u;
        if (!admit(session, seq, now) || command == Uuid{} || correlation == Uuid{} ||
            generation > DisplayWindow::maxGeneration || remaining <= ttl - 2000 + DisplayWindow::margin ||
            remaining > ttl) { close(); return OfferResult::closed; }
        for (std::size_t i = 0; i < used_; ++i)
            if (commands_[i] == command) return OfferResult::duplicate;
        if (used_ == commandLimit) { close(); return OfferResult::closed; }
        commands_[used_++] = command;
        if (!hasLease_ || !armed_ || generation != generation_ || anchor != anchor_) return OfferResult::rejected;
        if (now - sent_ >= remaining - (ttl - 2000) - DisplayWindow::margin)
            return OfferResult::expired;
        return display_.offer(now, sent_, remaining, generation, pose, longExpression) ? OfferResult::accepted : OfferResult::rejected;
    }

    // Capability requests share the command ledger. accepted means a fresh ID,
    // not permission.
    OfferResult request(Uuid session, std::uint32_t seq, Uuid id, Uuid correlation, std::uint64_t now) {
        if (!admit(session, seq, now) || id == Uuid{} || correlation == Uuid{}) { close(); return OfferResult::closed; }
        for (std::size_t i = 0; i < used_; ++i)
            if (commands_[i] == id) return OfferResult::duplicate;
        if (used_ == commandLimit) { close(); return OfferResult::closed; }
        commands_[used_++] = id;
        return OfferResult::accepted;
    }

    bool beginFrame(std::uint64_t now, studio::Expression& pose) {
        return ready(now) && display_.beginFrame(now, pose);
    }
    bool visible(std::uint64_t now) { return ready(now) && display_.visible(now); }
    std::uint64_t displayRemaining(std::uint64_t now) { return ready(now) ? display_.remaining(now) : 0; }
    bool heartbeatReady() const { return stage_ == Stage::ready && !waiting_; }
    bool welcomed() const { return stage_ == Stage::ready; }
    bool leased() const { return stage_ == Stage::ready && hasLease_; }
    bool armed() const { return armed_; }
    bool muted() const { return muted_; }
    std::uint64_t generation() const { return generation_; }
    std::uint32_t controlRevision() const { return controlRevision_; }
    std::uint32_t sceneRevision() const { return sceneRevision_; }
    // Valid only while leased().
    std::uint32_t anchor() const { return anchor_; }
    std::uint64_t anchorSent() const { return sent_; }

    // Reserve outgoing sequence for an ACK or diagnostic touch immediately before actual write.
    std::uint32_t outbound(std::uint64_t now) {
        if (!ready(now) || outgoing_ == UINT32_MAX) { close(); return 0; }
        return ++outgoing_;
    }

    bool tick(std::uint64_t now) {
        if (stage_ == Stage::closed) return false;
        if (now < lastNow_) return fail();
        lastNow_ = now;
        if ((stage_ == Stage::hello && now - phaseSince_ >= responseMs) ||
            (stage_ == Stage::ready && !hasLease_ && now - phaseSince_ >= leaseMs) ||
            (waiting_ && now - pendingSent_ >= responseMs) ||
            (hasLease_ && now - sent_ >= leaseMs)) return fail();
        display_.visible(now); // expire even if no network messages arrive
        return true;
    }

    void close() {
        stage_ = Stage::closed; display_.newSession(); session_ = {};
        armed_ = hasLease_ = waiting_ = false; muted_ = true;
        controlRevision_ = sceneRevision_ = 0; generation_ = 0; used_ = 0;
    }

private:
    enum class Stage { closed, hello, ready };
    bool fail() { close(); return false; }
    bool ready(std::uint64_t now) { return tick(now) && stage_ == Stage::ready; }
    bool admit(Uuid session, std::uint32_t seq, std::uint64_t now) {
        if (!ready(now) || session != session_ || incoming_ == UINT32_MAX || seq != incoming_ + 1) return fail();
        incoming_ = seq; return true;
    }
    Stage stage_ = Stage::closed;
    Uuid previous_{}, session_{}, device_{}, boot_{};
    std::array<Uuid, commandLimit> commands_{};
    std::size_t used_ = 0;
    DisplayWindow display_;
    std::uint64_t lastNow_ = 0, phaseSince_ = 0, sent_ = 0, pendingSent_ = 0, generation_ = 0;
    std::uint32_t incoming_ = 0, outgoing_ = 0, anchor_ = 0, pendingAnchor_ = 0, controlRevision_ = 0, sceneRevision_ = 0;
    bool armed_ = false, muted_ = true, hasLease_ = false, waiting_ = false;
};
}
