#pragma once

#include "CameraSession.hpp"
#include "K151Pins.hpp"
#include <esp_camera.h>

namespace koko::h3 {
// Describe a candidate only. The numeric port does not establish bus ownership.
inline bool describe_camera_config(int shared_port, camera_config_t& config) {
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

// Thin SDK binding. The h3-stable image wraps it with a bus check.
class SdkCameraAdapter {
public:
    explicit SdkCameraAdapter(const camera_config_t& config) : config_(config) {}
    bool init() { return esp_camera_init(&config_) == ESP_OK; }
    bool deinit() { return esp_camera_deinit() == ESP_OK; }
    CameraFrame acquire() {
        auto* frame = esp_camera_fb_get();
        if (!frame) return {};
        return {frame, frame->buf, frame->len, frame->width, frame->height, frame->format == PIXFORMAT_RGB565};
    }
    void release(void* token) { esp_camera_fb_return(static_cast<camera_fb_t*>(token)); }
private:
    camera_config_t config_;
};
}
