// Compile-only probe. No bus creation, camera initialization or runtime entry point.
#include "HeadSample.hpp"
#include <driver/i2c_master.h>
#include <esp_camera.h>
#include <type_traits>

namespace koko::h3 {
static_assert(std::is_same_v<decltype(&esp_camera_init), esp_err_t (*)(const camera_config_t*)>);
static_assert(std::is_same_v<decltype(&esp_camera_fb_get), camera_fb_t* (*)()>);
static_assert(std::is_same_v<decltype(&esp_camera_fb_return), void (*)(camera_fb_t*)>);

// A caller must supply an already authorized bus device. This only selects the
// output register and reads it. No sensitivity or power registers are written.
esp_err_t read_head_sample(i2c_master_dev_handle_t device, std::array<std::uint8_t, 3>& result) {
    if (!device) return ESP_ERR_INVALID_ARG;
    constexpr std::uint8_t output_register = 0x10;
    std::uint8_t raw = 0;
    const auto status = i2c_master_transmit_receive(device, &output_register, 1, &raw, 1, 100);
    if (status == ESP_OK) result = decode_head_sample(raw);
    return status;
}

// Validate metadata before a future consumer reads a frame. No frame is acquired.
bool valid_rgb565_frame(const camera_fb_t* frame) {
    return frame && frame->buf && frame->format == PIXFORMAT_RGB565 &&
           valid_rgb565_size(frame->width, frame->height, frame->len);
}
}
