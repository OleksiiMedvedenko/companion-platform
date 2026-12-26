#pragma once

#include <M5GFX.h>

namespace koko::h3 {
class M5DisplayAdapter {
public:
    M5DisplayAdapter(M5GFX& display, M5Canvas& canvas) : display_(display), canvas_(canvas) {}
    bool begin() {
        m5gfx::detect_config_t config{};
        config.fixed_board = m5gfx::board_t::board_M5StackChan;
        display_.setDetectConfig(config);
        return display_.init() && display_.getBoard() == m5gfx::board_t::board_M5StackChan &&
            display_.width() == 320 && display_.height() == 240 && display_.touch();
    }
    bool touch() {
        m5gfx::touch_point_t point{};
        return display_.getTouch(&point, 1) != 0;
    }
    // Detects a missing canvas or panel object only. The SPI writes report no
    // errors, so a dark or broken panel stays unseen: the operator checks it.
    bool present() {
        if (!canvas_.getBuffer() || !display_.getPanel()) return false;
        canvas_.pushSprite(0, 0);
        // The canvas is redrawn next, so wait for any DMA still reading it.
        display_.waitDMA();
        return true;
    }
private:
    M5GFX& display_;
    M5Canvas& canvas_;
};
}
