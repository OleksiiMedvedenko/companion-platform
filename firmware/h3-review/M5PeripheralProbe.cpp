// Link root only. No setup/loop or automatic hardware initialization.
#include "M5DisplayAdapter.hpp"
#include "DisplayAccess.hpp"
#include "SdkCameraAdapter.hpp"
#include <driver/i2c_master.h>

namespace koko::h3 {
esp_err_t read_head_sample(SharedBusGate&, i2c_master_dev_handle_t, std::array<std::uint8_t, 3>&);
}

extern "C" esp_err_t koko_h3_head_probe(koko::h3::SharedBusGate& gate, i2c_master_dev_handle_t device,
                                         std::array<std::uint8_t, 3>& result) {
    return koko::h3::read_head_sample(gate, device, result);
}

// Keep adapter methods reachable for the link review. No caller exists in the sketch.
extern "C" int koko_h3_peripheral_probe(koko::h3::DisplayAccess<koko::h3::M5DisplayAdapter>& display,
                                       koko::h3::CameraSession<koko::h3::SdkCameraAdapter>& camera,
                                       int operation, std::uint8_t* output, std::size_t capacity,
                                       std::size_t& written) {
    bool pressed = false;
    switch (operation) {
    case 0: return static_cast<int>(display.begin());
    case 1: return static_cast<int>(display.touch(pressed));
    case 2: return static_cast<int>(display.present());
    case 3: return static_cast<int>(camera.start());
    case 4: return static_cast<int>(camera.capture(output, capacity, written));
    case 5: return static_cast<int>(camera.stop());
    default: return -1;
    }
}
