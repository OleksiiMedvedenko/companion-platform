#pragma once

#include "HeadSample.hpp"
#include "SharedBusGate.hpp"
#include <atomic>
#include <cstring>

namespace koko::h3 {
struct CameraFrame {
    void* token = nullptr;
    const std::uint8_t* data = nullptr;
    std::size_t length = 0, width = 0, height = 0;
    bool rgb565 = false;
};

// Rough mean brightness 0-255 from the green bits of some pixels.
inline unsigned mean_luma(const std::uint8_t* data, std::size_t length) {
    std::uint32_t sum = 0, count = 0;
    for (std::size_t i = 0; i + 1 < length; i += 2 * 101, ++count)
        sum += static_cast<std::uint32_t>(((data[i] & 7) << 3 | data[i + 1] >> 5) << 2);
    return count ? sum / count : 0;
}

enum class CameraResult { ok, busy, cancelled, invalid_state, invalid_buffer, init_failed, no_frame, invalid_frame, stop_failed };
enum class CameraState { idle, active, faulted };

// Review candidate. The adapter owns SDK details. The caller must explicitly
// stop an active session and keep the adapter and gate alive throughout.
template<class Adapter>
class CameraSession {
public:
    CameraSession(Adapter& adapter, SharedBusGate& gate) : adapter_(adapter), gate_(gate) {}
    CameraSession(const CameraSession&) = delete;
    CameraSession& operator=(const CameraSession&) = delete;

    CameraResult start() {
        const auto epoch = stop_epoch_.load(std::memory_order_acquire);
        SharedBusGate::Lease operation(operation_gate_);
        if (!operation) return CameraResult::busy;
        SharedBusGate::Lease lease(gate_);
        if (!lease) return CameraResult::busy;
        if (state_ != CameraState::idle) return CameraResult::invalid_state;
        session_epoch_ = epoch;
        if (!adapter_.init()) {
            // Partial SDK initialization may have side effects. Require review
            // before retrying or attempting an unverified second teardown.
            state_ = CameraState::faulted;
            return CameraResult::init_failed;
        }
        state_ = CameraState::active;
        return stop_pending() ? CameraResult::cancelled : CameraResult::ok;
    }

    // Take and return one stale frame without copying it. May block like capture().
    CameraResult discard(unsigned* luma = nullptr) {
        SharedBusGate::Lease operation(operation_gate_);
        if (!operation) return CameraResult::busy;
        if (state_ != CameraState::active) return CameraResult::invalid_state;
        if (stop_pending()) return CameraResult::cancelled;
        const CameraFrame frame = adapter_.acquire();
        if (luma && frame.data) *luma = mean_luma(frame.data, frame.length);
        if (frame.token) adapter_.release(frame.token);
        if (stop_pending()) return CameraResult::cancelled;
        return frame.token ? CameraResult::ok : CameraResult::no_frame;
    }

    CameraResult capture(std::uint8_t* destination, std::size_t capacity, std::size_t& written) {
        written = 0;
        if (!destination || !capacity) return CameraResult::invalid_buffer;
        // Frame acquisition may wait for DMA. Keep the camera operation
        // serialized without holding the shared I2C gate during that wait.
        SharedBusGate::Lease operation(operation_gate_);
        if (!operation) return CameraResult::busy;
        if (state_ != CameraState::active) return CameraResult::invalid_state;
        if (stop_pending()) return CameraResult::cancelled;
        const CameraFrame frame = adapter_.acquire();
        if (!frame.token) return stop_pending() ? CameraResult::cancelled : CameraResult::no_frame;
        if (stop_pending()) {
            adapter_.release(frame.token);
            return CameraResult::cancelled;
        }
        // Every acquired token is returned, including malformed frames.
        const bool valid = frame.data && frame.rgb565 &&
            valid_rgb565_size(frame.width, frame.height, frame.length) &&
            frame.length == frame.width * frame.height * 2;
        CameraResult result = CameraResult::invalid_frame;
        if (valid && frame.length > capacity) result = CameraResult::invalid_buffer;
        if (valid && frame.length <= capacity) {
            std::memcpy(destination, frame.data, frame.length);
            written = frame.length;
            result = CameraResult::ok;
        }
        adapter_.release(frame.token);
        if (stop_pending()) {
            written = 0;
            return CameraResult::cancelled;
        }
        return result;
    }

    // One frame as a JPEG picture. taken() is called when the frame is there, before the encoder starts.
    template<class Taken>
    CameraResult picture(std::uint8_t* destination, std::size_t capacity, std::size_t& written, Taken taken) {
        written = 0;
        if (!destination || !capacity) return CameraResult::invalid_buffer;
        SharedBusGate::Lease operation(operation_gate_);
        if (!operation) return CameraResult::busy;
        if (state_ != CameraState::active) return CameraResult::invalid_state;
        if (stop_pending()) return CameraResult::cancelled;
        const CameraFrame frame = adapter_.acquire();
        if (!frame.token) return stop_pending() ? CameraResult::cancelled : CameraResult::no_frame;
        taken();
        const bool valid = frame.data && frame.rgb565 && valid_rgb565_size(frame.width, frame.height, frame.length) &&
            frame.length == frame.width * frame.height * 2;
        if (valid && !stop_pending()) written = adapter_.encode(frame, destination, capacity);
        adapter_.release(frame.token);
        if (stop_pending()) { written = 0; return CameraResult::cancelled; }
        return written ? CameraResult::ok : CameraResult::invalid_frame;
    }

    CameraResult stop() {
        // A busy stop must be retried by the owner after the operation returns.
        stop_epoch_.fetch_add(1, std::memory_order_acq_rel);
        SharedBusGate::Lease operation(operation_gate_);
        if (!operation) return CameraResult::busy;
        SharedBusGate::Lease lease(gate_);
        if (!lease) return CameraResult::busy;
        if (state_ != CameraState::active) return CameraResult::invalid_state;
        if (!adapter_.deinit()) {
            state_ = CameraState::faulted;
            return CameraResult::stop_failed;
        }
        state_ = CameraState::idle;
        return CameraResult::ok;
    }

private:
    bool stop_pending() const { return stop_epoch_.load(std::memory_order_acquire) != session_epoch_; }
    Adapter& adapter_;
    SharedBusGate& gate_;
    SharedBusGate operation_gate_;
    std::atomic<std::uint32_t> stop_epoch_{0};
    std::uint32_t session_epoch_ = 0;
    CameraState state_ = CameraState::idle;
};
}
