#include <Arduino.h>
#include "OtaReview.hpp"
#include "BootCheck.hpp"
#include "Confirm.hpp"
#include <M5GFX.h>
#include "H1FlashGuard.hpp"
#include "FaceState.hpp"
#include "StudioAnimation.hpp"

// Compile-only candidate. Hardware deployment is blocked by H0.
namespace {
koko::FaceState face(0);
koko::studio::Animation animation;
M5GFX display;
M5Canvas canvas(&display);
bool ready = false;
koko::h1::Consent consent;
bool failed = false;
koko::h1::BootCheck check;
const char* report = "WAIT";

koko::h1::Review ota = koko::h1::Review::blocked;
uint32_t lastReport = 0, lastTick = 0, lastRender = 0;
uint64_t elapsedMs = 0;

void render(const koko::studio::Frame& frame) {
    canvas.fillSprite(koko::studio::rgb565(koko::studio::background));
    koko::studio::draw(frame, [](double x, double y, double r, uint32_t color) {
        canvas.fillCircle(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)),
                          static_cast<int>(std::lround(r)), koko::studio::rgb565(color));
    });
    canvas.pushSprite(0, 0);
}

bool lcdPressed() {
    m5gfx::touch_point_t point{};
    return display.getTouch(&point, 1) != 0;
}
}

void setup() {
    Serial.begin(115200);
    // H1: NVS denied, one scoped trial confirmation, no broad M5Unified or StackChan BSP startup.
    if (!koko::h1::startupNvsWasBlocked()) {
        Serial.println("KOKO H1 BLOCKED: startup NVS guard was not reached");
        return;
    }
    m5gfx::detect_config_t cfg{};
    cfg.fixed_board = m5gfx::board_t::board_M5StackChan;
    display.setDetectConfig(cfg);
    if (!display.init() || display.getBoard() != m5gfx::board_t::board_M5StackChan ||
        display.width() != 320 || display.height() != 240 || !display.touch()) {
        Serial.println("KOKO H1 BLOCKED: fixed board/display/touch mismatch");
        return;
    }
    canvas.setColorDepth(16);
    if (!canvas.createSprite(320, 240)) {
        Serial.println("KOKO H1 BLOCKED: canvas allocation failed");
        return;
    }
    ota = koko::h1::inspectOta();
    check.begin(ota != koko::h1::Review::blocked, koko::h1::startupNvsWasBlocked(), ESP.getFreePsram() > 0);
    lastTick = lastRender = millis();
    face = koko::FaceState(lastTick);
    animation = koko::studio::Animation(0, lastTick ^ 0x73a129b5u);
    render(animation.sampleFrame(0));
    ready = true;
    Serial.println("KOKO H1.2 RC: offline; trial confirmation enabled");
}

void loop() {
    if (!ready) {
        delay(100);
        return;
    }
    const uint32_t now = millis();
    const bool pressed = lcdPressed();
    const bool admitted = face.update(now, pressed);
    check.touch(admitted, pressed, face.stablePressed());
    if (admitted) {
        Serial.println("touch lcd admitted");
    }
    elapsedMs += static_cast<uint32_t>(now - lastTick);
    lastTick = now;
    animation.change(face.frame().happy ? koko::studio::Expression::happy : koko::studio::Expression::neutral, elapsedMs);
    if (now - lastRender >= 40) {
        lastRender = now;
        render(animation.sampleFrame(elapsedMs));
        using State = koko::h1::BootCheck::State;
        const auto result = check.observe(elapsedMs + static_cast<uint32_t>(millis() - now),
                                          ESP.getFreePsram() > 0);
        const bool healthy = result == State::readyForReview;
        if (!failed && ota == koko::h1::Review::trial &&
            consent.poll(now, healthy, pressed, face.stablePressed())) {
            if (koko::h1::confirmOnce()) {
                ota = koko::h1::Review::alreadyValid;
                Serial.println("OTA1 VALID verified");
            } else {
                failed = true;
                Serial.println("OTA confirmation uncertain; STOP and inspect");
            }
        }
        report = failed ? "UNKNOWN_STOP" : result == State::blocked ? "BLOCKED" :
                 !healthy ? "WAIT" : ota == koko::h1::Review::trial ? "HOLD_4S_RELEASE" : "PASS";
    }
    if (now - lastReport >= 5000) {
        lastReport = now;
        Serial.printf("H1.2-RC ota=%s check=%s uptime_ms=%lu heap_free=%lu psram_free=%lu\n",
                      failed ? "UNKNOWN" : ota == koko::h1::Review::trial ? "PENDING" :
                      ota == koko::h1::Review::alreadyValid ? "VALID" : "BLOCKED",
                      report, static_cast<unsigned long>(now),
                      static_cast<unsigned long>(ESP.getFreeHeap()),
                      static_cast<unsigned long>(ESP.getFreePsram()));
    }
    delay(10);
}
