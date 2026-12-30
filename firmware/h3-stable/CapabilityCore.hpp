#pragma once
#include "CapabilityOutbox.hpp"

namespace koko::h3 {
using device::AckResult;
using device::Capability;
using device::CapabilityRequest;
using device::EndReason;
using device::FaultReason;
using device::Refusal;
using device::Uuid;

// PROVISIONAL bounds. The contract leaves them open until target measurements.
inline constexpr std::uint64_t provisionalCaptureMs = 10000; // from applied to End
inline constexpr std::uint64_t provisionalDrainMs = 10000;   // from cancel to camera stopped

inline constexpr std::uint64_t moveLimitMs = 5000;           // from applied to End

// Compiled in means advertised. Speaker and microphone are not here:
// every request for them is refused as unsupported.
// 0 leaves the camera driver out of the image and out of hello.
#ifndef KOKO_H3_CAMERA
#define KOKO_H3_CAMERA 1
#endif
inline constexpr device::CapabilitySet compiledCapabilities = device::bit(Capability::headTouch) | device::bit(Capability::motion) | device::bit(Capability::idleMotion) |
    (KOKO_H3_CAMERA ? device::bit(Capability::camera) : 0);
constexpr bool endsOnMute(Capability capability) { return capability != Capability::headTouch && capability != Capability::camera; }

struct RequestFacts {
    bool advertised = true, recover = false, command = false;
    bool faulted = false, armed = true, generation = true, anchor = true, late = false, muted = false;
    bool granted = true, media = true, busy = false, draining = false;
};
struct Verdict {
    AckResult result;
    Refusal refusal;
    constexpr bool operator==(const Verdict& o) const { return result == o.result && refusal == o.refusal; }
};
// First match wins. notCalibrated is not used: every move checks the position first.
constexpr Verdict decide(const RequestFacts& f) {
    const auto no = [](Refusal reason) constexpr { return Verdict{AckResult::rejected, reason}; };
    if (!f.advertised) return no(Refusal::unsupported);
    if (f.faulted && !f.recover) return no(Refusal::faulted);
    if (!f.armed && !f.recover) return no(Refusal::disarmed);
    if (!f.generation) return no(Refusal::staleGeneration);
    if (!f.anchor) return no(Refusal::staleAnchor);
    if (f.late) return {AckResult::expired, Refusal::none};
    if (f.muted && !f.recover) return no(Refusal::muted);
    if (f.command && !f.granted) return no(Refusal::disabled);
    if (f.command && !f.media) return no(Refusal::mediaUnavailable);
    if (f.busy && !f.recover) return no(Refusal::busy);
    if (f.recover && !f.faulted) return no(Refusal::notFaulted);
    if (f.draining) return no(Refusal::busy);
    return {AckResult::applied, Refusal::none};
}
constexpr std::uint64_t startDeadline(std::uint64_t anchorSent, std::uint32_t remaining) {
    return anchorSent + remaining - device::DisplayWindow::margin;
}
// anchor + duration - (2000 - remaining) - margin, without going below zero.
constexpr std::uint64_t grantDeadline(std::uint64_t anchorSent, std::uint32_t duration, std::uint32_t remaining) {
    const std::uint64_t sum = anchorSent + duration + remaining, less = 2000 + device::DisplayWindow::margin;
    return sum > less ? sum - less : 0;
}
static_assert(grantDeadline(0, 1000, 2000) == 990 && grantDeadline(0, 1000, 1500) == 490 && grantDeadline(0, 1000, 11) == 0);
static_assert(startDeadline(0, 2000) == 1990 && startDeadline(1000, 211) == 1201);

// Deterministic state of all grants, one camera and one motion operation, faults and touch
// limits. No I/O, no clock and no threads. The caller passes monotonic time and
// must close the session whenever a bool method returns false.
class CapabilityCore {
public:
    static constexpr std::uint64_t touchGapMs = 2000;
    static constexpr std::uint32_t touchLimit = 256;
    struct Session { bool leased, armed; std::uint64_t generation; std::uint32_t anchor; std::uint64_t anchorSent; bool muted; };

    void sessionOpened() { open_ = true; reported_ = false; touches_ = 0; generation_ = 0; outbox_.clear(); }
    // Session loss ends everything locally, without messages. Only the camera
    // drain, latched faults and the touch interval survive.
    void sessionClosed(std::uint64_t now) {
        open_ = reported_ = media_ = false;
        grants_ = {};
        if (op_.state != State::none) finish(now);
        move_ = {};
        outbox_.clear();
    }

    // First heartbeat echo of a session: report what was latched before it.
    bool echoed() {
        if (reported_) return true;
        reported_ = true;
        return !faulted() || outbox_.pushFault();
    }

    bool control(bool armed, bool muted, std::uint64_t generation, std::uint64_t now) {
        const bool changed = generation != generation_;
        generation_ = generation;
        for (const auto capability : compiled) {
            if (armed && !changed && !(muted && endsOnMute(capability))) continue;
            if (!drop(capability, !armed ? EndReason::stop : changed ? EndReason::generation : EndReason::muted,
                      !armed ? Refusal::disarmed : changed ? Refusal::staleGeneration : Refusal::muted, now)) return false;
        }
        return true;
    }

    // captureBlocked: worker, transfer or frame buffer still belongs to an
    // earlier capture although the camera itself has stopped.
    bool request(const CapabilityRequest& r, bool duplicate, const Session& s, bool captureBlocked, std::uint64_t now) {
        using Type = CapabilityRequest::Type;
        const bool restrictive = device::CapabilityDecoder::restrictive(r.type);
        const auto generation = restrictive ? s.generation : r.generation;
        const auto answer = [&](AckResult result, Refusal reason = Refusal::none) {
            return ack(r.capability, r.id, r.correlation, generation, result, reason);
        };
        if (duplicate) return answer(AckResult::duplicate);
        const bool advertised = device::contains(compiledCapabilities, r.capability);
        if (restrictive) {
            if (!advertised) return answer(AckResult::rejected, Refusal::unsupported);
            // Without a microphone nothing can be released.
            if (r.type == Type::release) return answer(AckResult::rejected, Refusal::notActive);
            const auto& held = grants_[device::slot(r.capability)];
            const bool current = held.active && held.id == r.reference;
            return answer(AckResult::applied) && (!current || drop(r.capability, EndReason::revoked, Refusal::disabled, now));
        }
        const auto& held = grants_[device::slot(r.capability)];
        const bool camera = r.capability == Capability::camera, motion = r.capability == Capability::motion;
        // A gesture of a conversation may use the permission to look around.
        const auto& idle = grants_[device::slot(Capability::idleMotion)];
        const bool borrowed = r.type == Type::motion && r.order.gesture() && idle.active && idle.id == r.reference;
        const auto expires = grantDeadline(s.anchorSent, r.value, r.remaining);
        RequestFacts f;
        f.advertised = advertised;
        f.recover = r.type == Type::recover;
        f.command = r.type != Type::grant && !f.recover;
        f.faulted = faults_[device::slot(r.capability)] != FaultReason::none;
        f.armed = s.armed;
        f.generation = r.generation == s.generation;
        f.anchor = s.leased && r.anchor == s.anchor;
        f.late = now >= startDeadline(s.anchorSent, r.remaining) || (r.type == Type::grant && now >= expires);
        f.muted = s.muted && endsOnMute(r.capability);
        f.granted = (held.active && held.id == r.reference) || borrowed;
        f.media = media_ || motion;
        f.busy = motion ? move_.state != State::none : camera && (op_.state != State::none || (f.command && captureBlocked));
        f.draining = locked_ || (camera && cameraOn_);
        const auto verdict = decide(f);
        if (verdict.result != AckResult::applied) return answer(verdict.result, verdict.refusal);
        if (f.recover) { faults_[device::slot(r.capability)] = FaultReason::none; return answer(AckResult::applied); }
        if (r.type == Type::grant) {
            grants_[device::slot(r.capability)] = {true, r.id, expires};
            return answer(AckResult::applied);
        }
        if (motion) { // Its only ACK follows moveStarted() or a refusal.
            move_ = {State::pending, r.id, r.correlation, r.generation, startDeadline(s.anchorSent, r.remaining), 0};
            order_ = r.order; borrowed_ = borrowed;
            return true;
        }
        // Capture. Its only ACK follows cameraStarted() or a refusal.
        op_ = {State::pending, r.id, r.correlation, r.generation, startDeadline(s.anchorSent, r.remaining), 0};
        cameraOn_ = true; launched_ = viewRuns_ = false;
        view_ = r.view;
        return true;
    }

    bool tick(std::uint64_t now) {
        bool ok = true;
        if (op_.state == State::pending && now >= op_.deadline) {
            ok = ack(Capability::camera, op_.id, op_.correlation, op_.generation, AckResult::expired);
            finish(now);
        } else if (op_.state == State::applied && now >= op_.deadline) ok = end(EndReason::timeout, now);
        if (move_.state == State::pending && now >= move_.deadline) {
            const auto late = move_;
            move_ = {};
            ok = ack(Capability::motion, late.id, late.correlation, late.generation, AckResult::expired) && ok;
        } else if (move_.state == State::applied && now >= move_.deadline) ok = moveEnded(EndReason::timeout) && ok;
        for (const auto capability : compiled) {
            const auto& held = grants_[device::slot(capability)];
            if (held.active && now >= held.expires) ok = drop(capability, EndReason::grantExpired, Refusal::disabled, now) && ok;
        }
        if (cameraOn_ && op_.state == State::none && now - drainSince_ >= provisionalDrainMs &&
            faults_[device::slot(Capability::camera)] == FaultReason::none)
            ok = fault(Capability::camera, FaultReason::timeout, EndReason::timeout, now) && ok;
        return ok;
    }

    // Motion events. The owner loop starts the move and reports its end.
    bool moveWaiting() const { return move_.state == State::pending; }
    bool moving() const { return move_.state == State::applied; }
    const device::HeadOrder& order() const { return order_; }
    bool moveStarted(std::uint64_t now) {
        if (move_.state != State::pending) return true;
        move_.state = State::applied;
        move_.deadline = now + moveLimitMs;
        return ack(Capability::motion, move_.id, move_.correlation, move_.generation, AckResult::applied);
    }
    bool moveEnded(EndReason reason) {
        if (move_.state != State::applied) return true;
        Outgoing item;
        item.kind = Outgoing::Kind::end;
        item.capability = Capability::motion; item.end = reason;
        item.id = move_.id; item.correlation = move_.correlation; item.number = move_.generation;
        move_ = {};
        return outbox_.push(item);
    }

    // Camera events, in the order the worker produces them.
    bool captureWaiting() const { return op_.state == State::pending && !launched_; }
    void cameraLaunched() { launched_ = true; }
    bool cameraStarted(std::uint64_t now) {
        if (op_.state != State::pending) return true;
        op_.state = State::applied;
        op_.deadline = view_ ? UINT64_MAX : now + provisionalCaptureMs; // a view ends with its grant
        viewRuns_ = view_;
        return ack(Capability::camera, op_.id, op_.correlation, op_.generation, AckResult::applied);
    }
    // Not started for lack of memory. Nothing is latched, a later try may work.
    bool cameraRefused(std::uint64_t now) {
        if (op_.state != State::pending) return true;
        const bool ok = ack(Capability::camera, op_.id, op_.correlation, op_.generation, AckResult::rejected, Refusal::busy);
        finish(now);
        return ok;
    }
    void cameraStopped() { cameraOn_ = launched_ = viewRuns_ = false; }
    bool captureFailed(EndReason reason, std::uint64_t now) { return op_.state != State::applied || end(reason, now); }
    bool transferDone(std::uint32_t bytes, std::uint64_t now) {
        if (op_.state != State::applied) return true;
        op_.bytes = bytes;
        return end(EndReason::completed, now);
    }
    void progress(std::uint32_t bytes) { if (op_.state == State::applied) op_.bytes = bytes; }

    void mediaOpened() { media_ = grants_[device::slot(Capability::camera)].active; }
    bool mediaLost(std::uint64_t now) { return drop(Capability::camera, EndReason::mediaLost, Refusal::mediaUnavailable, now); }

    // Latches until recover or reboot. The first reason is kept.
    bool fault(Capability capability, FaultReason reason, EndReason endReason, std::uint64_t now) {
        if (!device::contains(compiledCapabilities, capability) || reason == FaultReason::none) return true;
        bool ok = drop(capability, endReason, Refusal::faulted, now);
        auto& latched = faults_[device::slot(capability)];
        if (latched != FaultReason::none) return ok;
        latched = reason;
        return (!reported_ || outbox_.pushFault()) && ok;
    }

    // Boot-time refusal, for example an unsafe motor rail. A hardware fault that
    // recover cannot clear: like after a failed deinit, the answer is busy.
    bool lockOut(std::uint64_t now) {
        locked_ = true;
        bool ok = true;
        for (const auto capability : compiled) ok = fault(capability, FaultReason::hardware, EndReason::hardware, now) && ok;
        return ok;
    }
    bool lockedOut() const { return locked_; }

    // Dropped touches are not an error and are never sent later.
    bool headTouch(const Uuid& event, std::uint32_t zone, std::uint32_t heldMs, std::uint64_t now) {
        const auto& held = grants_[device::slot(Capability::headTouch)];
        if (!open_ || !held.active || zone < 1 || zone > 3 || heldMs > 10000 || event == Uuid{} ||
            (touched_ && now - touchedAt_ < touchGapMs) || outbox_.touchWaiting()) return true;
        if (++touches_ > touchLimit) return false;
        touched_ = true; touchedAt_ = now;
        Outgoing item;
        item.kind = Outgoing::Kind::headTouch;
        item.id = event; item.correlation = held.id; item.zone = zone; item.value = heldMs; item.number = now;
        return outbox_.push(item);
    }
    bool lcdTouch(const Uuid& event, std::uint64_t now) {
        if (!open_ || event == Uuid{} || outbox_.touchWaiting()) return true;
        if (++touches_ > touchLimit) return false;
        Outgoing item;
        item.kind = Outgoing::Kind::lcdTouch;
        item.id = event; item.number = now;
        return outbox_.push(item);
    }

    // The renderer must show the capture indicator while this is true.
    bool indicator() const { return cameraOn_; }
    bool operating() const { return op_.state != State::none; }
    bool applied() const { return op_.state == State::applied; }
    bool viewWanted() const { return view_; }
    // From the start of the camera until it is off again: the head may move meanwhile.
    bool viewing() const { return viewRuns_; }
    bool media() const { return media_; }
    bool mediaWanted() const { return grants_[device::slot(Capability::camera)].active; }
    bool granted(Capability capability) const { return grants_[device::slot(capability)].active; }
    const Uuid& cameraGrant() const { return grants_[device::slot(Capability::camera)].id; }
    const Uuid& operation() const { return op_.id; }
    const device::FaultSet& faults() const { return faults_; }
    CapabilityOutbox& outbox() { return outbox_; }

private:
    static constexpr std::array<Capability, 4> compiled{Capability::headTouch, Capability::camera, Capability::motion, Capability::idleMotion};
    enum class State : std::uint8_t { none, pending, applied };
    struct Grant { bool active = false; Uuid id{}; std::uint64_t expires = 0; };
    // deadline: latest start while pending, latest End once applied.
    struct Operation {
        State state = State::none;
        Uuid id{}, correlation{};
        std::uint64_t generation = 0, deadline = 0;
        std::uint32_t bytes = 0;
    };

    bool faulted() const {
        for (const auto reason : faults_) if (reason != FaultReason::none) return true;
        return false;
    }
    bool ack(Capability capability, const Uuid& id, const Uuid& correlation, std::uint64_t generation,
             AckResult result, Refusal refusal = Refusal::none) {
        Outgoing item;
        item.kind = Outgoing::Kind::ack;
        item.capability = capability; item.result = result; item.refusal = refusal;
        item.id = id; item.correlation = correlation; item.number = generation;
        return outbox_.push(item);
    }
    bool end(EndReason reason, std::uint64_t now) {
        Outgoing item;
        item.kind = Outgoing::Kind::end;
        item.capability = Capability::camera; item.end = reason; item.value = op_.bytes;
        item.id = op_.id; item.correlation = op_.correlation; item.number = op_.generation;
        finish(now);
        return outbox_.push(item);
    }
    // The operation is over. The camera may still have to stop.
    void finish(std::uint64_t now) {
        op_ = {};
        if (!launched_) cameraOn_ = false;
        drainSince_ = now;
    }
    // End a grant and its operation. A start that never happened gets its only ACK.
    bool drop(Capability capability, EndReason reason, Refusal pending, std::uint64_t now) {
        grants_[device::slot(capability)] = {};
        if (capability == Capability::motion || (capability == Capability::idleMotion && borrowed_)) {
            if (move_.state != State::pending) return moveEnded(reason);
            const auto refused = move_;
            move_ = {};
            return ack(Capability::motion, refused.id, refused.correlation, refused.generation, AckResult::rejected, pending);
        }
        if (capability != Capability::camera) return true;
        media_ = false;
        if (op_.state == State::none) return true;
        if (op_.state == State::applied) return end(reason, now);
        const bool ok = ack(Capability::camera, op_.id, op_.correlation, op_.generation, AckResult::rejected, pending);
        finish(now);
        return ok;
    }

    std::array<Grant, device::capabilityCount> grants_{};
    device::FaultSet faults_{};
    Operation op_{}, move_{};
    device::HeadOrder order_{};
    bool borrowed_ = false; // the move uses the idle motion grant
    CapabilityOutbox outbox_;
    std::uint64_t drainSince_ = 0, touchedAt_ = 0, generation_ = 0;
    std::uint32_t touches_ = 0;
    bool open_ = false, reported_ = false, media_ = false, cameraOn_ = false, launched_ = false, touched_ = false, locked_ = false,
         view_ = false, viewRuns_ = false;
};
}
