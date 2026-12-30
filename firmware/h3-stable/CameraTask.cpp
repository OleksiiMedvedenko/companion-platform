#include "StableTasks.hpp"
#include "h3-stable/CapabilityCore.hpp"
#if KOKO_H3_CAMERA
#include "h3-stable/InternalBus.hpp"
#include "h3-review/SdkCameraAdapter.hpp"
#include <esp_heap_caps.h>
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
std::atomic<unsigned> cameraHeapRefusals{0};
namespace {
// The SDK takes one DMA block (30,720 bytes for QVGA RGB565, here with a small margin)
// and a 4 KB task stack, both internal. The reserve for Wi-Fi and both TLS
// connections is PROVISIONAL.
constexpr std::size_t dmaBlock = 30720 + 512, sdkStack = 4096 + 1024, heapReserve = 16 * 1024;
bool memoryReady() {
    constexpr auto internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    bool ok = heap_caps_get_free_size(internal) >= dmaBlock + sdkStack + heapReserve;
    if (ok) { // Try both blocks together: the free sizes alone hide fragmentation.
        void* dma = heap_caps_malloc(dmaBlock, MALLOC_CAP_DMA | internal);
        void* task = heap_caps_malloc(sdkStack, internal);
        ok = dma && task;
        heap_caps_free(task);
        heap_caps_free(dma);
    }
    return ok;
}
class BoardCamera {
public:
    explicit BoardCamera(const camera_config_t& config) : sdk_(config) {}
    bool init() {
        i2c_master_bus_handle_t bus = nullptr;
        if (!borrowInternalBus(bus)) return false;
        probeAllowed.store(true);
        const bool ok = sdk_.init();
        probeAllowed.store(false);
        if (ok) brighten(); // without it the photo is only darker
        return ok;
    }
    bool deinit() { return sdk_.deinit(); }
    CameraFrame acquire() { return sdk_.acquire(); }
    std::size_t encode(const CameraFrame& frame, std::uint8_t* to, std::size_t capacity) { return sdk_.encode(frame, to, capacity); }
    void release(void* token) { sdk_.release(token); }
private:
    // The driver lets the automatic exposure of the GC0308 use at most 480 lines, which leaves
    // a room in the evening black. Three times as long only slows the frames down, and only in
    // the dark. The value is a multiple of the 120 lines of its flicker step.
    static void brighten() {
        constexpr std::uint8_t values[][2]{{0xfe, 0x00}, {0xe8, 0x05}, {0xe9, 0xa0}, {0xea, 0x05}, {0xeb, 0xa0}, {0xec, 0x20}};
        auto* sensor = esp_camera_sensor_get();
        if (!sensor || !sensor->set_reg) return;
        for (const auto& value : values) if (sensor->set_reg(sensor, value[0], 0xff, value[1]) < 0) return;
    }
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
    const auto clock = [] { return static_cast<std::uint32_t>(xTaskGetTickCount() * portTICK_PERIOD_MS); };
    const auto ready = [] { // a head move or a new connection may just be giving memory back
        for (int i = 0; i < 3; ++i) {
            if (memoryReady()) return true;
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        cameraHeapRefusals.fetch_add(1);
        return false;
    };
    for (;;) if (!camera.worker.run(wait, clock, ready)) vTaskDelay(pdMS_TO_TICKS(10));
}
}
bool startCameraTask(CameraSlot& slot, SharedBusGate& gate, std::uint8_t* frame, std::size_t size) {
    camera_config_t config;
    if (handle || !frame || !describe_camera_config(k151_i2c_port, config)) return false;
    auto* camera = new (storage) Camera(config, gate, slot, frame, size);
    handle = xTaskCreateStatic(run, "companion-cam", sizeof stack / sizeof *stack, camera, 1, stack, &control);
    return handle != nullptr;
}
unsigned cameraStackFree() { return handle ? static_cast<unsigned>(uxTaskGetStackHighWaterMark(handle) * sizeof *stack) : 0; }
}
#else
#include <atomic>
namespace koko::h3 {
std::atomic<unsigned> cameraHeapRefusals{0};
bool startCameraTask(CameraSlot&, SharedBusGate&, std::uint8_t*, std::size_t) { return true; }
unsigned cameraStackFree() { return 0; }
}
#endif
