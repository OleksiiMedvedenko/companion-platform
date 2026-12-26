#include "StableTasks.hpp"
#include "h3-stable/CapabilityCore.hpp"
#if KOKO_H3_CAMERA
#include "h3-stable/InternalBus.hpp"
#include "h3-review/SdkCameraAdapter.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <new>

namespace {
constexpr std::uint8_t gc0308Address = 0x21;
std::atomic<bool> probeAllowed{false};
}
// The SDK tries every known sensor address until one answers, including 0x68,
// the head sensor, and would then write to it. Only the fitted GC0308 is
// probed, once per start.
extern "C" int __real_SCCB_Probe(std::uint8_t address);
extern "C" int __wrap_SCCB_Probe(std::uint8_t address) {
    if (address != gc0308Address || !probeAllowed.exchange(false)) return ESP_ERR_NOT_FOUND;
    return __real_SCCB_Probe(address);
}
// Never let the SDK create an I2C bus. The port belongs to M5GFX.
extern "C" int __wrap_SCCB_Init(int, int) { return ESP_ERR_NOT_SUPPORTED; }

namespace koko::h3 {
namespace {
class BoardCamera {
public:
    explicit BoardCamera(const camera_config_t& config) : sdk_(config) {}
    bool init() {
        i2c_master_bus_handle_t bus = nullptr;
        if (!borrowInternalBus(bus)) return false;
        probeAllowed.store(true);
        const bool ok = sdk_.init();
        probeAllowed.store(false);
        return ok;
    }
    bool deinit() { return sdk_.deinit(); }
    CameraFrame acquire() { return sdk_.acquire(); }
    void release(void* token) { sdk_.release(token); }
private:
    SdkCameraAdapter sdk_;
};
struct Camera {
    Camera(const camera_config_t& config, SharedBusGate& gate, CameraSlot& slot, std::uint8_t* frame, std::size_t size)
        : board(config), session(board, gate), worker(session, slot, frame, size) {}
    BoardCamera board;
    CameraSession<BoardCamera> session;
    CameraWorker<CameraSession<BoardCamera>> worker;
};
alignas(Camera) unsigned char storage[sizeof(Camera)];
StaticTask_t control;
StackType_t stack[8192];
TaskHandle_t handle = nullptr;

void run(void* argument) {
    auto& camera = *static_cast<Camera*>(argument);
    const auto wait = [] { vTaskDelay(pdMS_TO_TICKS(3)); };
    for (;;) if (!camera.worker.run(wait)) vTaskDelay(pdMS_TO_TICKS(10));
}
}
bool startCameraTask(CameraSlot& slot, SharedBusGate& gate, std::uint8_t* frame, std::size_t size) {
    camera_config_t config;
    if (handle || !frame || !describe_camera_config(k151_i2c_port, config)) return false;
    auto* camera = new (storage) Camera(config, gate, slot, frame, size);
    handle = xTaskCreateStatic(run, "koko-cam", sizeof stack / sizeof *stack, camera, 1, stack, &control);
    return handle != nullptr;
}
unsigned cameraStackFree() { return handle ? static_cast<unsigned>(uxTaskGetStackHighWaterMark(handle) * sizeof *stack) : 0; }
}
#else
namespace koko::h3 {
bool startCameraTask(CameraSlot&, SharedBusGate&, std::uint8_t*, std::size_t) { return true; }
unsigned cameraStackFree() { return 0; }
}
#endif
