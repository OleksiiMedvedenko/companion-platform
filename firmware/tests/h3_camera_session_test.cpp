#include "../h3-review/CameraSession.hpp"
#include <array>
#include <cassert>

using namespace koko::h3;
struct FakeCamera {
    bool init_ok = true, stop_ok = true;
    int starts = 0, stops = 0, returns = 0, acquisitions = 0;
    std::array<std::uint8_t, 4> pixels{1, 2, 3, 4};
    CameraFrame frame{this, pixels.data(), 4, 2, 1, true};
    void (*on_acquire)(void*) = nullptr;
    void* context = nullptr;
    bool init() { ++starts; return init_ok; }
    bool deinit() { ++stops; return stop_ok; }
    CameraFrame acquire() { ++acquisitions; if (on_acquire) on_acquire(context); return frame; }
    void release(void* token) { assert(token == this); ++returns; }
};

int main() {
    SharedBusGate gate;
    FakeCamera camera;
    CameraSession<FakeCamera> session(camera, gate);
    std::array<std::uint8_t, 4> output{};
    std::size_t written = 99;
    assert(session.capture(output.data(), output.size(), written) == CameraResult::invalid_state && written == 0);
    {
        SharedBusGate::Lease display(gate);
        assert(display && session.start() == CameraResult::busy && camera.starts == 0);
    }
    assert(session.discard() == CameraResult::invalid_state && camera.acquisitions == 0);
    assert(session.start() == CameraResult::ok);
    {
        SharedBusGate::Lease display(gate);
        assert(display);
        assert(session.capture(output.data(), output.size(), written) == CameraResult::ok);
    }
    camera.returns = 0;
    assert(session.discard() == CameraResult::ok && camera.returns == 1);
    camera.frame.token = nullptr;
    assert(session.discard() == CameraResult::no_frame && camera.returns == 1);
    camera.frame.token = &camera;
    camera.returns = 0;
    assert(session.start() == CameraResult::invalid_state && camera.starts == 1);
    assert(session.capture(nullptr, 4, written) == CameraResult::invalid_buffer);
    assert(session.capture(output.data(), 2, written) == CameraResult::invalid_buffer && camera.returns == 1);
    camera.frame.rgb565 = false;
    assert(session.capture(output.data(), 4, written) == CameraResult::invalid_frame && camera.returns == 2);
    camera.frame.rgb565 = true;
    camera.frame.length = 3;
    assert(session.capture(output.data(), 4, written) == CameraResult::invalid_frame && camera.returns == 3);
    camera.frame.length = 4;
    camera.frame.token = nullptr;
    assert(session.capture(output.data(), 4, written) == CameraResult::no_frame && camera.returns == 3);
    camera.frame.token = &camera;
    assert(session.capture(output.data(), 4, written) == CameraResult::ok && written == 4);
    assert(output == camera.pixels && camera.returns == 4);
    {
        SharedBusGate::Lease display(gate);
        assert(session.stop() == CameraResult::busy);
    }
    assert(session.capture(output.data(), 4, written) == CameraResult::cancelled);
    assert(session.stop() == CameraResult::ok && camera.stops == 1);
    assert(session.stop() == CameraResult::invalid_state);
    FakeCamera interrupted;
    CameraSession<FakeCamera> interruptible(interrupted, gate);
    interrupted.context = &interruptible;
    interrupted.on_acquire = [](void* context) {
        auto* active = static_cast<CameraSession<FakeCamera>*>(context);
        assert(active->stop() == CameraResult::busy);
    };
    assert(interruptible.start() == CameraResult::ok);
    assert(interruptible.capture(output.data(), 4, written) == CameraResult::cancelled);
    assert(written == 0 && interrupted.returns == 1);
    assert(interruptible.capture(output.data(), 4, written) == CameraResult::cancelled);
    assert(interruptible.stop() == CameraResult::ok);
    interrupted.returns = 0;
    assert(interruptible.start() == CameraResult::ok);
    assert(interruptible.discard() == CameraResult::cancelled && interrupted.returns == 1);
    assert(interruptible.discard() == CameraResult::cancelled && interrupted.returns == 1);
    assert(interruptible.stop() == CameraResult::ok);
    camera.init_ok = false;
    assert(session.start() == CameraResult::init_failed);
    assert(session.start() == CameraResult::invalid_state && camera.starts == 2);

    FakeCamera failing_stop;
    failing_stop.stop_ok = false;
    CameraSession<FakeCamera> second(failing_stop, gate);
    assert(second.start() == CameraResult::ok);
    assert(second.stop() == CameraResult::stop_failed);
    assert(second.start() == CameraResult::invalid_state);
    assert(second.capture(output.data(), 4, written) == CameraResult::invalid_state);
}
