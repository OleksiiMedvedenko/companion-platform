#pragma once
#include "../device/MediaWire.hpp"
#include "../h3-review/CameraSession.hpp"

namespace koko::h3 {
// PROVISIONAL. After init, frames are thrown away until auto exposure had time to
// settle. The frame limit only guards against a clock that stands still.
inline constexpr unsigned provisionalStaleFrames = 2, provisionalSettleFrames = 90;
inline constexpr std::uint32_t provisionalSettleMs = 1500;
// A dark room needs longer exposures, and the sensor gets there only step by step.
inline constexpr std::uint32_t provisionalDarkMs = 3500;
inline constexpr unsigned provisionalDark = 70;

// How the last photo settled, for the serial report. No picture content.
struct CameraExposure { std::atomic<unsigned> frames{0}, first{0}, last{0}, settleMs{0}; };

// Handoff between the control thread and the camera worker. One operation at a
// time. Nothing here waits. The worker owns the frame buffer until `stopped`.
class CameraSlot {
public:
    static constexpr std::uint32_t started = 1, stopped = 2, frame = 4, noFrame = 8, invalidFrame = 16,
        initFailed = 32, stopFailed = 64, noMemory = 128;
    // Control thread. begin() must not be called unless idle(). After a failed
    // init or deinit the slot never becomes idle again: only a reboot helps.
    bool idle() const { return !operation_ || (status() & stopped); }
    bool begin() {
        if (!idle() || operation_ == UINT32_MAX) return false;
        status_.store(0, std::memory_order_relaxed);
        requested_.store(++operation_, std::memory_order_release);
        return true;
    }
    void cancel() { cancelled_.store(operation_, std::memory_order_release); }
    std::uint32_t status() const { return status_.load(std::memory_order_acquire); }

    // Worker.
    std::uint32_t take() {
        const auto next = requested_.load(std::memory_order_acquire);
        if (next == taken_) return 0;
        return taken_ = next;
    }
    bool cancelled(std::uint32_t operation) const { return cancelled_.load(std::memory_order_acquire) == operation; }
    CameraExposure& exposure() { return exposure_; }
    void mark(std::uint32_t flags) { status_.fetch_or(flags, std::memory_order_release); }
private:
    std::atomic<std::uint32_t> requested_{0}, cancelled_{0}, status_{0};
    CameraExposure exposure_;
    std::uint32_t operation_ = 0; // control thread
    std::uint32_t taken_ = 0;     // worker
};

// Runs the blocking SDK calls. Only its own task may call run(). wait() yields
// for a few milliseconds and is used only while the shared bus is busy. ready()
// says whether init can get its memory: a failed init would last until reboot.
// clock() is a wrapping millisecond counter.
template<class Session>
class CameraWorker {
public:
    CameraWorker(Session& session, CameraSlot& slot, std::uint8_t* buffer, std::size_t capacity)
        : session_(session), slot_(slot), buffer_(buffer), capacity_(capacity) {}
    CameraWorker(const CameraWorker&) = delete;
    CameraWorker& operator=(const CameraWorker&) = delete;

    template<class Wait, class Clock, class Ready = bool (*)()>
    bool run(Wait wait, Clock clock, Ready ready = [] { return true; }) {
        const auto operation = slot_.take();
        if (!operation) return false;
        auto result = CameraResult::cancelled;
        do {
            if (slot_.cancelled(operation)) { slot_.mark(CameraSlot::stopped); return true; }
            if (!ready()) { slot_.mark(CameraSlot::noMemory | CameraSlot::stopped); return true; }
            result = session_.start();
            if (result == CameraResult::busy) wait();
        } while (result == CameraResult::busy);
        // A failed init may have left the sensor running, so it is not "stopped".
        if (result != CameraResult::ok) { slot_.mark(CameraSlot::initFailed); return true; }
        slot_.mark(CameraSlot::started);

        const auto stop = [&] { return slot_.cancelled(operation); };
        auto& exposure = slot_.exposure();
        const std::uint32_t since = clock();
        unsigned frames = 0, luma = 0;
        for (; frames < provisionalSettleFrames && result == CameraResult::ok && !stop() &&
               (frames < provisionalStaleFrames || clock() - since < (luma < provisionalDark ? provisionalDarkMs : provisionalSettleMs)); ++frames) {
            result = session_.discard(&luma);
            if (frames == 0) exposure.first = luma;
        }
        exposure.frames = frames;
        exposure.settleMs = clock() - since;
        std::size_t written = 0;
        if (result == CameraResult::ok && !stop()) {
            result = session_.capture(buffer_, capacity_, written);
            if (result == CameraResult::ok && written != device::cameraFrameBytes) result = CameraResult::invalid_frame;
            if (result == CameraResult::ok) exposure.last = mean_luma(buffer_, written);
        }
        // Report a failed frame before deinit, which may take a while.
        if (result == CameraResult::no_frame) slot_.mark(CameraSlot::noFrame);
        else if (result != CameraResult::ok) slot_.mark(CameraSlot::invalidFrame);

        auto ended = CameraResult::busy;
        while ((ended = session_.stop()) == CameraResult::busy) wait();
        if (ended != CameraResult::ok) {
            // The slot stays taken, so nobody else will clear the picture.
            if (written) std::memset(buffer_, 0, written);
            slot_.mark(CameraSlot::stopFailed);
            return true;
        }
        const bool complete = result == CameraResult::ok && written == device::cameraFrameBytes && !stop();
        slot_.mark(complete ? CameraSlot::stopped | CameraSlot::frame : CameraSlot::stopped);
        return true;
    }
private:
    Session& session_;
    CameraSlot& slot_;
    std::uint8_t* buffer_;
    std::size_t capacity_;
};
}
