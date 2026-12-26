// Compile-only probe. No bus creation, camera initialization or runtime entry point.
#include "AudioFormat.hpp"
#include "HeadSample.hpp"
#include "HeadTouch.hpp"
#include "K151Pins.hpp"
#include "RailProbe.hpp"
#include "SdkCameraAdapter.hpp"
#include <driver/i2c_master.h>
#include <esp_camera.h>
#include <type_traits>

namespace koko::h3 {
static_assert(std::is_same_v<decltype(&esp_camera_init), esp_err_t (*)(const camera_config_t*)>);
static_assert(std::is_same_v<decltype(&esp_camera_fb_get), camera_fb_t* (*)()>);
static_assert(std::is_same_v<decltype(&esp_camera_fb_return), void (*)(camera_fb_t*)>);

// Compile the binding without providing a runtime entry point.
CameraResult probe_camera_session(CameraSession<SdkCameraAdapter>& session, int operation,
                                  std::uint8_t* output, std::size_t capacity, std::size_t& written) {
    switch (operation) {
    case 0: return session.start();
    case 1: return session.capture(output, capacity, written);
    case 2: return session.stop();
    default: return CameraResult::invalid_state;
    }
}

// Describe a candidate only. The numeric port does not establish bus ownership.
bool describe_camera_config(int shared_port, camera_config_t& config) {
    if (!valid_shared_port(shared_port)) return false;
    config = {};
    config.pin_pwdn = -1;
    config.pin_reset = -1;
    config.pin_xclk = -1;
    config.pin_sccb_sda = -1;
    config.pin_sccb_scl = -1;
    config.sccb_i2c_port = shared_port;
    config.pin_d0 = k151_camera_data[0];
    config.pin_d1 = k151_camera_data[1];
    config.pin_d2 = k151_camera_data[2];
    config.pin_d3 = k151_camera_data[3];
    config.pin_d4 = k151_camera_data[4];
    config.pin_d5 = k151_camera_data[5];
    config.pin_d6 = k151_camera_data[6];
    config.pin_d7 = k151_camera_data[7];
    config.pin_vsync = k151_vsync;
    config.pin_href = k151_href;
    config.pin_pclk = k151_pclk;
    config.xclk_freq_hz = k151_external_clock_hz;
    config.pixel_format = PIXFORMAT_RGB565;
    config.frame_size = FRAMESIZE_QVGA;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
    return true;
}

// A caller must supply an already authorized bus device. This only selects the
// output register and reads it. No sensitivity or power registers are written.
esp_err_t read_head_sample(SharedBusGate& gate, i2c_master_dev_handle_t device,
                           std::array<std::uint8_t, 3>& result) {
    if (!device) return ESP_ERR_INVALID_ARG;
    SharedBusGate::Lease lease(gate);
    if (!lease) return ESP_ERR_TIMEOUT;
    std::uint8_t raw = 0;
    const auto status = i2c_master_transmit_receive(device, &head_output_register, 1, &raw, 1, 100);
    if (status == ESP_OK) result = decode_head_sample(raw);
    return status;
}

// Validate metadata before a future consumer reads a frame. No frame is acquired.
bool valid_rgb565_frame(const camera_fb_t* frame) {
    return frame && frame->buf && frame->format == PIXFORMAT_RGB565 &&
           valid_rgb565_size(frame->width, frame->height, frame->len);
}
}
