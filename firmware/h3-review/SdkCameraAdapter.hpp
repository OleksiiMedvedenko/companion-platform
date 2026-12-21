#pragma once

#include "CameraSession.hpp"
#include <esp_camera.h>

namespace koko::h3 {
// Compile-only binding. No caller may start this adapter on hardware yet.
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
