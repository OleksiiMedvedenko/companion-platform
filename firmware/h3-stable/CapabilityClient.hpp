#pragma once
#include <cstring>
#include "../device/DeviceClient.hpp"
#include "CameraWorker.hpp"
#include "CapabilityCore.hpp"
#include "MediaLink.hpp"

namespace koko::h3 {
// Control-thread owner of one session: the unchanged DeviceClient for display
// frames plus the capability core. Never blocks. The camera worker and the media
// task see only the slot, the link and the frame buffer.
//
// showIndicator(bool) sets the capture indicator for this and all later frames
// and presents one now. It returns true only after that frame was submitted.
class CapabilityClient {
public:
    enum class Next { none, frame, failed };

    // frame: PSRAM, at least device::cameraFrameBytes. Without it the camera
    // stays refused.
    CapabilityClient(CameraSlot& camera, MediaLink& media, std::uint8_t* frame, std::size_t size)
        : camera_(camera), media_(media), frame_(size >= device::cameraFrameBytes ? frame : nullptr) {
        if (!frame_) core_.fault(Capability::camera, FaultReason::initFailed, EndReason::hardware, 0);
    }
    CapabilityClient(const CapabilityClient&) = delete;
    CapabilityClient& operator=(const CapabilityClient&) = delete;

    device::DeviceClient& display() { return client_; }
    const CapabilityCore& core() const { return core_; }
    bool indicatorShown() const { return shown_; }

    bool start(bool authenticated, Uuid device, Uuid boot, std::uint64_t now, device::WireOutput& out) {
        core_.sessionClosed(now); enforce();
        if (!client_.start(authenticated, device, boot, now, out) ||
            !device::capabilityHelloFrame(out, device, boot, compiledCapabilities)) return false;
        device_ = device; boot_ = boot;
        core_.sessionOpened();
        stateSent_ = false;
        return true;
    }

    template<class Submit>
    bool receive(std::string_view text, std::uint64_t now, Submit submit, device::WireOutput& out) {
        out.clear();
        auto& window = client_.window();
        if (!window.tick(now) || !advance(now)) return fail(now, submit);
        CapabilityRequest request;
        const auto kind = decoder_.read(text, request);
        if (kind == device::CapabilityDecoder::Result::invalid) return fail(now, submit);
        if (kind == device::CapabilityDecoder::Result::request) {
            const auto admitted = window.request(request.session, request.seq, request.id, request.correlation, now);
            if (admitted == device::OfferResult::closed) return fail(now, submit);
            const CapabilityCore::Session session{window.leased(), window.armed(), window.generation(), window.anchor(), window.anchorSent(), window.muted()};
            const bool blocked = !frame_ || dirty_ || !camera_.idle() || !media_.transferIdle();
            if (!core_.request(request, admitted == device::OfferResult::duplicate, session, blocked, now)) return fail(now, submit);
            enforce();
            return true;
        }
        const auto revision = window.controlRevision();
        if (!client_.receive(text, now, submit, out)) return fail(now, submit);
        // Everything ends here, before the caller can queue the ACK in out.
        if (window.controlRevision() != revision && !core_.control(window.armed(), window.muted(), window.generation(), now)) return fail(now, submit);
        if (window.leased() && !core_.echoed()) return fail(now, submit);
        enforce();
        return true;
    }

    // Call before a batch of input: a capture sent right after the welcome must
    // see the open connection. Only opens, so it cannot delay or undo a Stop.
    void noteMedia() { if (!media_.lost() && media_.opened() && !core_.media()) core_.mediaOpened(); }

    template<class Clock, class Submit>
    bool poll(Clock clock, Submit submit, device::WireOutput& out, bool allowSubmit = true) {
        return client_.poll(clock, submit, out, allowSubmit) || fail(clock(), submit);
    }

    // Call on every loop pass, with or without a session: the camera drain and
    // the indicator outlive both. false means the session must be closed.
    // allowStart=false holds back a new capture while input is still waiting.
    template<class Indicator>
    bool service(std::uint64_t now, Indicator showIndicator, bool allowStart = true) {
        bool ok = advance(now);
        ok = cameraEvents(now) && ok;
        ok = mediaEvents(now) && ok;
        enforce();
        if (dirty_ && !launched_ && !transferring_) {
            std::memset(frame_, 0, device::cameraFrameBytes);
            dirty_ = false;
        }
        return indicate(now, showIndicator, allowStart) && ok;
    }

    // While motor power is on: a photo would keep the bus that switches it off.
    // An accepted capture waits, and shooting() tells the owner loop to end the move.
    void holdCamera(bool held) { held_ = held; }

    // Sent when it changed, not more often than every stateGapMs, and never before the first echo.
    static constexpr std::uint64_t stateGapMs = 500;
    bool report(device::DeviceState state, std::uint64_t now) {
        state.sceneRevision = client_.window().sceneRevision();
        const bool fresh = !stateSent_ || !(state == state_);
        if (!client_.leased() || !fresh || (stateSent_ && now - stateAt_ < stateGapMs)) return true;
        state_ = state; stateAt_ = now; stateSent_ = true;
        return core_.outbox().pushState();
    }
    bool moveStarted(std::uint64_t now) { return core_.moveStarted(now); }
    bool moveEnded(EndReason reason) { return core_.moveEnded(reason); }

    bool lcdTouch(const Uuid& event, std::uint64_t now) { return core_.lcdTouch(event, now); }
    bool headTouch(const Uuid& event, std::uint32_t zone, std::uint32_t heldMs, std::uint64_t now) {
        return core_.headTouch(event, zone, heldMs, now);
    }
    // For faults seen outside this class, such as a missing head sensor.
    bool reportFault(Capability capability, FaultReason reason, std::uint64_t now) {
        const bool ok = core_.fault(capability, reason, EndReason::hardware, now);
        enforce();
        return ok;
    }

    bool lockOut(std::uint64_t now) {
        const bool ok = core_.lockOut(now);
        enforce();
        return ok;
    }

    // Moves one outbox entry. Call only while the send ring is empty.
    Next next(std::uint64_t now, device::WireOutput& out, Outgoing& item) {
        out.clear();
        if (!core_.outbox().pop(item)) return Next::none;
        return encode(out, client_.session(), client_.window().outbound(now), item, core_.faults(), state_, now) ? Next::frame : Next::failed;
    }

    template<class Submit>
    bool disconnect(std::uint64_t now, Submit submit) {
        core_.sessionClosed(now);
        enforce();
        return client_.disconnect(submit);
    }

private:
    static constexpr std::uint64_t mediaRetryMs = 1000; // provisional

    template<class Submit> bool fail(std::uint64_t now, Submit submit) { disconnect(now, submit); return false; }
    bool advance(std::uint64_t now) {
        if (transferring_ && !core_.viewWanted()) core_.progress(media_.sentBytes());
        const bool ok = core_.tick(now);
        enforce();
        return ok;
    }
    // Pass the core's decision to the other tasks. Only sets flags.
    void enforce() {
        if (launched_ && !core_.operating()) camera_.cancel();
        if (transferring_ && !core_.operating()) media_.cancel();
        if (media_.requested() && !core_.mediaWanted()) media_.close();
    }
    bool cameraEvents(std::uint64_t now) {
        if (!launched_) return true;
        const auto status = camera_.status(), fresh = status & ~seen_;
        seen_ = status;
        bool ok = true;
        if (fresh & CameraSlot::started) ok = core_.cameraStarted(now) && ok;
        if (fresh & CameraSlot::noMemory) ok = core_.cameraRefused(now) && ok;
        if (fresh & CameraSlot::initFailed) ok = core_.fault(Capability::camera, FaultReason::initFailed, EndReason::hardware, now) && ok;
        if (fresh & CameraSlot::noFrame) ok = core_.captureFailed(EndReason::noFrame, now) && ok;
        if (fresh & CameraSlot::invalidFrame) ok = core_.captureFailed(EndReason::invalidFrame, now) && ok;
        if (fresh & CameraSlot::stopFailed) ok = core_.fault(Capability::camera, FaultReason::hardware, EndReason::hardware, now) && ok;
        if (core_.viewing() && core_.applied() && !transferring_ && camera_.picture()) {
            const auto size = camera_.picture();
            media_.send({core_.operation(), frame_, size, device::MediaKind::view, viewIndex_});
            viewIndex_ += device::cameraChunks(size);
            transferring_ = true;
        }
        if (!(fresh & CameraSlot::stopped)) return ok;
        launched_ = false;
        core_.cameraStopped();
        if ((fresh & CameraSlot::frame) && core_.applied() && !core_.viewWanted()) {
            media_.send({core_.operation(), frame_, device::cameraFrameBytes});
            transferring_ = true;
        }
        return ok;
    }
    bool mediaEvents(std::uint64_t now) {
        bool ok = true;
        if (transferring_ && media_.transferIdle()) {
            transferring_ = false;
            if (core_.viewWanted()) camera_.taken();
            else if (media_.transferSent()) ok = core_.transferDone(device::cameraFrameBytes, now);
        }
        if (media_.lost()) {
            // Losing an open connection ends the grant. A failed attempt does not.
            if (core_.media()) ok = core_.mediaLost(now) && ok;
            media_.close();
            retryAt_ = now + mediaRetryMs;
        } else noteMedia();
        if (!core_.mediaWanted()) retryAt_ = 0;
        else if (!media_.requested() && media_.idle() && now >= retryAt_)
            media_.open({client_.session(), device_, boot_, core_.cameraGrant()});
        return ok;
    }
    template<class Indicator>
    bool indicate(std::uint64_t now, Indicator& showIndicator, bool allowStart) {
        bool ok = true;
        const bool wanted = core_.indicator();
        if (!allowStart && core_.captureWaiting()) return ok;
        if (wanted != shown_) {
            if (showIndicator(wanted)) shown_ = wanted;
            else if (wanted && core_.captureWaiting()) {
                // Never start unseen. The screen state is unknown, so clear it next time.
                ok = core_.fault(Capability::camera, FaultReason::hardware, EndReason::hardware, now);
                shown_ = true;
            }
        }
        if (shown_ && !held_ && core_.captureWaiting() && camera_.begin(core_.viewWanted())) {
            launched_ = dirty_ = true;
            seen_ = viewIndex_ = 0;
            core_.cameraLaunched();
        }
        return ok;
    }

    device::DeviceClient client_;
    device::CapabilityDecoder decoder_;
    CapabilityCore core_;
    CameraSlot& camera_;
    MediaLink& media_;
    std::uint8_t* frame_;
    Uuid device_{}, boot_{};
    std::uint64_t retryAt_ = 0, stateAt_ = 0;
    device::DeviceState state_{};
    bool stateSent_ = false;
    std::uint32_t seen_ = 0, viewIndex_ = 0;
    // launched_: the worker owns the camera and the buffer.
    // transferring_: the media task reads the buffer.
    bool launched_ = false, transferring_ = false, dirty_ = false, shown_ = false, held_ = false;
};
}
