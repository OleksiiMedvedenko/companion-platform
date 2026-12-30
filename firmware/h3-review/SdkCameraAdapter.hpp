#pragma once

#include "CameraSession.hpp"
#include "K151Pins.hpp"
#include <esp_camera.h>
#include <img_converters.h>
#include <cstring>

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

inline constexpr std::uint8_t viewQuality = 60; // about 10 KB for a room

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
    // 0 when it does not fit. The encoder writes in small pieces and reads the high byte first, as the driver delivers it.
    std::size_t encode(const CameraFrame& frame, std::uint8_t* destination, std::size_t capacity) {
        struct Out { std::uint8_t* data; std::size_t capacity, size; bool ok; } out{destination, capacity, 0, true};
        const auto write = [](void* argument, std::size_t, const void* data, std::size_t length) -> std::size_t {
            auto& to = *static_cast<Out*>(argument);
            if (!data || !length) return 0;
            if (length > to.capacity - to.size) { to.ok = false; return 0; }
            std::memcpy(to.data + to.size, data, length);
            to.size += length;
            return length;
        };
        const bool done = fmt2jpg_cb(const_cast<std::uint8_t*>(frame.data), frame.length, static_cast<std::uint16_t>(frame.width),
            static_cast<std::uint16_t>(frame.height), PIXFORMAT_RGB565, viewQuality, write, &out);
        return done && out.ok ? out.size : 0;
    }
    void release(void* token) { esp_camera_fb_return(static_cast<camera_fb_t*>(token)); }
private:
    camera_config_t config_;
};
}
