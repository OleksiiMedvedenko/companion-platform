#pragma once
#include "../device/DevicePipe.hpp"
#include "CapabilityClient.hpp"
#include "../h3-review/HeadDrive.hpp"

namespace koko::h3 {
constexpr FaultReason fault_reason(HeadFault fault) {
    switch (fault) {
    case HeadFault::none: return FaultReason::none;
    case HeadFault::load: case HeadFault::heat: case HeadFault::voltage: return FaultReason::powerLimit;
    case HeadFault::late: return FaultReason::timeout;
    default: return FaultReason::hardware;
    }
}
struct HeadTap { Uuid event{}; std::uint32_t zone = 0, heldMs = 0; };

// H3 counterpart of device::DevicePump with the same pipe and epoch rules.
// Control ACK, display ACK and heartbeat enter the ring directly. Everything
// else waits in the outbox and moves one at a time into an empty ring.
class CapabilityPump {
public:
    CapabilityPump(device::DevicePipe& pipe, CameraSlot& camera, MediaLink& media, std::uint8_t* frame, std::size_t size)
        : pipe_(pipe), client_(camera, media, frame, size) {}

    std::uint64_t displayRemaining(std::uint64_t now) { return live() ? client_.display().displayRemaining(now) : 0; }
    bool reviewReady() {
        auto& display = client_.display();
        return live() && !needsClear_ && display.leased() && !display.armed() && display.applied() && touchQueued_;
    }
    // Remembered for this boot, so a reconnect after the PC Stop does not undo it.
    bool reviewPassed() const { return reviewPassed_; }
    bool connected() const { return live(); }
    bool armed() { return live() && client_.display().armed(); }
    bool tapSeen() const { return live() && touchQueued_; }
    // Stopped by the PC in this session. The wire sends one flag for "not armed
    // yet" and "stopped", so only a lost arm counts as Stop.
    bool quiet() { return live() && armedSeen_ && !client_.display().armed(); }
    // Draw the capture indicator in every frame while this is true.
    bool indicator() const { return client_.core().indicator(); }
    // The head must keep still: a photo, or the start of a live view.
    bool shooting() const { return indicator() && !client_.core().viewing(); }
    void holdCamera(bool held) { client_.holdCamera(held); }
    bool headTouchGranted() const { return client_.core().granted(Capability::headTouch); }
    bool idleMotionGranted() const { return client_.core().granted(Capability::idleMotion); }
    const CapabilityClient& client() const { return client_; }

    // A named move. It waits until the owner loop starts it, and active() says whether it may go on.
    bool moveWaiting() const { return live() && client_.core().moveWaiting(); }
    bool moveActive() const { return live() && client_.core().moving(); }
    const device::HeadOrder& order() const { return client_.core().order(); }
    bool moveStarted(std::uint64_t now) { return client_.moveStarted(now); }
    bool moveEnded(EndReason reason) { return client_.moveEnded(reason); }

    const device::Look& look() { return client_.display().look(); }
    bool talking(std::uint64_t now) { return live() && client_.display().talking(now); }
    int mood() { return client_.display().mood(); }
    // A held joystick. The motion permission allows it, Stop and Mute end it.
    bool steering(std::uint64_t now) { return steerable() && client_.display().steering(now); }
    bool steerable() { return armed() && client_.core().granted(Capability::motion); }
    int stickYaw() { return client_.display().stickYaw(); }
    int stickPitch() { return client_.display().stickPitch(); }
    studio::Expression talkPose() { return client_.display().talkPose(); }
    bool report(const device::DeviceState& state, std::uint64_t now) { return !live() || client_.report(state, now); }

    // Call on every loop pass, also without a network and after a local stop.
    // tap and head are fresh events with IDs never used before in this boot.
    template<class Clock, class Submit, class Indicator>
    bool step(Clock clock, Submit submit, Indicator showIndicator, Uuid device, Uuid boot,
              std::uint32_t heap, std::uint32_t psram, const Uuid* tap = nullptr, const HeadTap* head = nullptr) {
        const auto active = pipe_.epoch();
        if (needsClear_) {
            pipe_.close(active);
            needsClear_ = !client_.disconnect(clock(), submit);
            client_.service(clock(), showIndicator);
            return false;
        }
        if (active != current_) {
            if (!client_.disconnect(clock(), submit)) { pipe_.close(active); current_ = 0; needsClear_ = true; return false; }
            current_ = active; touchQueued_ = armedSeen_ = false;
            if (active) {
                const auto now = clock();
                heartbeatAt_ = now; sentHeartbeat_ = false;
                if (!client_.start(true, device, boot, now, out_) || !queue(now)) return fail(clock(), submit);
            }
        }
        client_.noteMedia();
        // Finish the whole batch first: a Stop in it cancels what came before.
        for (unsigned i = 0; i < device::DevicePipe::slots && pipe_.incoming(in_); ++i) {
            if (!current_ || in_.epoch != current_) continue;
            const auto now = clock();
            if (pipe_.epoch() != current_ || !device::DevicePipe::fresh(now, in_.stamp) ||
                !client_.receive(in_.text(), now, submit, out_) || !queue(clock())) return fail(clock(), submit);
        }
        if (!current_) { client_.service(clock(), showIndicator); return true; }
        if (pipe_.epoch() != current_) return fail(clock(), submit);
        const auto guarded = [&](studio::Expression pose) {
            return (pose == studio::Expression::neutral || pipe_.epoch() == current_) && submit(pose);
        };
        // A waiting message may be Stop, so start nothing new before reading it.
        const bool quiet = !pipe_.incomingPending();
        if (!client_.poll(clock, guarded, out_, quiet) || !queue(clock())) return fail(clock(), submit);
        if (!client_.service(clock(), showIndicator, quiet)) return fail(clock(), submit);
        auto now = clock();
        auto& display = client_.display();
        if (display.armed()) armedSeen_ = true;
        if (display.heartbeatReady() && (!sentHeartbeat_ || now - heartbeatAt_ >= 1000)) {
            if (!display.heartbeat(now, now, heap, psram, out_) || !queue(now)) return fail(now, submit);
            heartbeatAt_ = now; sentHeartbeat_ = true;
        }
        if (tap && display.welcomed() && sentHeartbeat_ && !client_.lcdTouch(*tap, clock())) return fail(clock(), submit);
        if (head && !client_.headTouch(head->event, head->zone, head->heldMs, clock())) return fail(clock(), submit);
        if (pipe_.outgoingEmpty()) {
            now = clock();
            Outgoing item;
            const auto next = client_.next(now, out_, item);
            if (next == CapabilityClient::Next::failed || !queue(now)) return fail(now, submit);
            if (next == CapabilityClient::Next::frame && item.kind == Outgoing::Kind::lcdTouch && display.leased() && display.armed())
                touchQueued_ = true;
        }
        if (reviewReady()) reviewPassed_ = true;
        return pipe_.epoch() == current_ || fail(clock(), submit);
    }

    // Local hold-to-stop. Ends the session, every grant and the capture at once.
    // Keep calling step() afterwards until indicator() is false.
    template<class Submit>
    bool halt(std::uint64_t now, Submit submit) {
        pipe_.close(pipe_.epoch());
        current_ = 0;
        needsClear_ = !client_.disconnect(now, submit);
        return !needsClear_;
    }
    // Refuses every capability until reboot. Operator recovery cannot undo it.
    bool lockOut(std::uint64_t now) { return client_.lockOut(now); }
    bool lockedOut() const { return client_.core().lockedOut(); }
    bool reportFault(Capability capability, FaultReason reason, std::uint64_t now) {
        return client_.reportFault(capability, reason, now);
    }

private:
    bool live() const { return current_ != 0 && pipe_.epoch() == current_; }
    bool queue(std::uint64_t now) { return pipe_.enqueue(current_, now, out_); }
    template<class Submit>
    bool fail(std::uint64_t now, Submit submit) {
        pipe_.close(current_);
        needsClear_ = !client_.disconnect(now, submit);
        current_ = 0;
        return false;
    }
    device::DevicePipe& pipe_;
    CapabilityClient client_;
    device::DevicePipe::Incoming in_{};
    device::WireOutput out_{};
    std::uint32_t current_ = 0;
    std::uint64_t heartbeatAt_ = 0;
    bool sentHeartbeat_ = false, needsClear_ = false, touchQueued_ = false, armedSeen_ = false, reviewPassed_ = false;
};
}
