// H3 STAGE 2 CANDIDATE - NOT APPROVED. H2.13 behavior plus head touch, camera and idle head moves.
#include <Arduino.h>
#include <M5GFX.h>
#undef bit // Arduino macro, clashes with koko::device::bit
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <algorithm>
#include <cstring>
#include <optional>
#include "KoKoH1/src/StudioAnimation.hpp"
#include "KoKoH1/src/StudioEffects.hpp"
#include "KoKoH1/src/FaceState.hpp"
#include "ProvisionPacket.hpp"
#include "StableLifecycle.hpp"
#include "StableTasks.hpp"
#include "h3-review/M5DisplayAdapter.hpp"
#include "h3-stable/Aliveness.hpp"
#include "h3-stable/CapabilityPump.hpp"
#include "h3-stable/Drowsy.hpp"
#include "h3-stable/InternalBus.hpp"
#include "h3-stable/LocalInputs.hpp"
#include "h3-stable/LocalReaction.hpp"
#include "h3-stable/Rest.hpp"
#include "h3-stable/SlotReview.hpp"

extern "C" bool koko_radio_startup_blocked();
extern "C" unsigned koko_radio_denies();
extern "C" const char* koko_network_phase();
extern "C" int koko_network_error();

namespace {
using namespace koko::device;
using namespace koko::radio;
using koko::stable::Lifecycle;
using State = Lifecycle::State;
using Action = Lifecycle::Action;
using Expression = koko::studio::Expression;
namespace h3 = koko::h3;

M5GFX display;
M5Canvas canvas(&display);
koko::studio::Animation animation;
koko::FaceState lcd(0);
Lifecycle lifecycle;
ProvisionPacket packet;
Provision provision{};
Uuid device{}, boot{};
h3::SharedBusGate busGate; // every user of internal I2C port 1
h3::M5DisplayAdapter panel(display, canvas);
h3::DisplayAccess<h3::M5DisplayAdapter> screen(panel, busGate);
h3::LcdSample lcdSample;
h3::HeadBus headBus;
h3::HeadControl head(busGate, headBus);
h3::LocalReaction reaction;
h3::IdleHead idleHead;
h3::Aliveness aliveness;
bool alive = false, wasAlive = false, hostDrew = false;
h3::Rest rest;
h3::Drowsy drowsy;
h3::Petting petting;
bool leaning = false; // the one move that goes on under a hand
unsigned leans = 0;
std::optional<h3::HeadPose> wish; // one move for falling asleep or waking up
constexpr h3::HeadPose asleepPose{0, h3::idleLimits.pitchLow};
h3::CameraSlot cameraSlot;
h3::MediaLink mediaLink;
h3::BootRail rail;
std::optional<h3::CapabilityPump> pump;
std::uint8_t* frameBuffer = nullptr;
std::uint32_t eventSeq = 0;
bool ready = false, started = false, reviewEligible = false, capturing = false;
std::uint64_t naturalEnd = 0, lastRender = 0, lastReport = 0, lastPump = 0, lastMoving = 0, lastStill = 0;
koko::h1::Review ota = koko::h1::Review::blocked;

std::uint64_t now() { return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000; }
bool render(std::uint64_t stamp) {
    canvas.fillSprite(koko::studio::rgb565(koko::studio::background));
    auto frame = animation.sampleFrame(stamp);
    if (naturalEnd) frame = koko::studio::fadeToNeutral(frame, stamp < naturalEnd ? naturalEnd - stamp : 0);
    if (rest.stage() != h3::Rest::Stage::awake) h3::drowsy_face(frame, drowsy.lids(stamp));
    const auto emit = [](double x, double y, double r, std::uint32_t color) {
        canvas.fillCircle(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)),
                          static_cast<int>(std::lround(r)), koko::studio::rgb565(color));
    };
    koko::studio::draw(frame, emit);
    koko::studio::drawExpressionEffects(frame, emit);
    // Drawn last, so no expression can cover them.
    if (capturing) { // red dot with a white ring, top right
        canvas.fillCircle(296, 24, 18, TFT_WHITE);
        canvas.fillCircle(296, 24, 14, TFT_RED);
    }
    if (pump && pump->lockedOut()) canvas.fillRect(8, 8, 16, 16, TFT_ORANGE); // capabilities locked, top left
    const bool shown = screen.present() == h3::DisplayResult::ok;
    lastRender = now();
    return shown;
}
bool show(Expression pose) {
    if (!ready) return false;
    const auto stamp = now();
    naturalEnd = 0;
    if (pose == Expression::neutral) animation.cut(pose, stamp);
    else animation.change(pose, stamp);
    render(stamp);
    return true;
}
bool submit(Expression pose) { hostDrew = true; return (pose == Expression::neutral || lifecycle.state() == State::running) && show(pose); }
bool showIndicator(bool on) {
    if (!ready) return false;
    capturing = on;
    return render(now());
}
Uuid nextEvent() {
    Uuid event = boot;
    const auto seq = ++eventSeq;
    for (unsigned i = 0; i < 4; ++i) event[12 + i] = static_cast<std::uint8_t>(seq >> (i * 8));
    return event;
}
void stopped(bool eligible) {
    reviewEligible = eligible;
    lifecycle.fail(); packet.reset(); wipeBytes(&provision, sizeof provision);
    pump->halt(now(), submit); // revokes the media link before its task ends
    if (started) { h3::stopMediaTask(); koko_network_worker_stop(); }
    show(Expression::neutral);
    Serial.println(KOKO_FIRMWARE_LABEL " STOPPED; NO AUTO REARM");
}
void openWindow() {
    show(Expression::neutral);
    // Never interpret queued USB bytes from before a physical grant.
    for (unsigned i = 0; i < 256 && Serial.available(); ++i) Serial.read();
    if (Serial.available()) { stopped(false); return; }
    packet.reset(); Serial.println(KOKO_FIRMWARE_LABEL " READY FOR USB PROVISION");
}
void printRail() {
    Serial.printf(KOKO_FIRMWARE_LABEL " rail boot %s\n", h3::rail_text(rail.before).data());
    Serial.printf(KOKO_FIRMWARE_LABEL " rail display %s released=%u switched_off=%u capabilities=%s\n", h3::rail_text(rail.after).data(),
        rail.busReleased ? 1u : 0u, rail.switchedOff ? 1u : 0u, rail.allowed() ? "ALLOWED" : "LOCKED");
}
void report(std::uint64_t at, bool pressed) {
    const bool review = reviewEligible && lifecycle.withinTrial(at) && koko_radio_denies() == 0 &&
        koko_network_worker_quiesced() && h3::mediaTaskQuiesced() && !pump->indicator() && !h3::headMoving() &&
        koko_network_pipe()->epoch() == 0 && !pressed && !lcd.stablePressed();
    Serial.printf(KOKO_FIRMWARE_LABEL " state=%u ota=%s net=%s error=%d guard_denies=%u review=%s uptime_ms=%llu heap=%lu psram=%lu\n",
        static_cast<unsigned>(lifecycle.state()), lifecycle.pending() ? "PENDING" : "VALID",
        koko_network_phase(), koko_network_error(), koko_radio_denies(), review ? "READY" :
        lifecycle.pending() && lifecycle.state() == State::running && pump->reviewPassed() ? "HOLD_STOP" : "WAIT",
        static_cast<unsigned long long>(at), static_cast<unsigned long>(ESP.getFreeHeap()),
        static_cast<unsigned long>(ESP.getFreePsram()));
    const auto& d = diagnostics;
    Serial.printf(KOKO_FIRMWARE_LABEL " radio attempts=%u assoc=%u ip=%u disconnects=%u reason=%u ip_timeouts=%u start=%d reconnect=%d stop=%d\n",
        d.attempts.load(), d.associated.load(), d.gotIp.load(), d.disconnects.load(), d.disconnectReason.load(),
        d.ipTimeouts.load(), d.startCode.load(), d.reconnectCode.load(), d.stopCode.load());
    const auto wss = [](const char* name, const Diagnostics& w) {
        Serial.printf(KOKO_FIRMWARE_LABEL " %s tcp=%u tls=%u ws=%u sessions=%u failures=%u stage=%s code=%d flags=%08lx\n",
            name, w.tcpOk.load(), w.tlsOk.load(), w.wsOk.load(), w.sessions.load(), w.wssFailures.load(),
            stageName(w.stage.load(std::memory_order_acquire)), w.code.load(), static_cast<unsigned long>(w.verifyFlags.load()));
    };
    wss("wss", d);
    wss("media", h3::mediaDiagnostics);
    const auto* move = h3::headReport();
    Serial.printf(KOKO_FIRMWARE_LABEL " servo result=%s moves=%u lively=%u rest=%u leans=%u\n", move ? move->result : "running", h3::headMoves(),
        alive ? 1u : 0u, static_cast<unsigned>(rest.stage()), leans);
    if (move && h3::headMoves()) {
        const auto& p = move->power;
        const auto& l = move->line;
        const auto& t = move->totals;
        Serial.printf(KOKO_FIRMWARE_LABEL " servo total done=%u faults=%u lag=%d load_yaw=%d load_pitch=%d dv_low=%d c=%d\n",
            t.done, t.faults, t.lag, t.loadYaw, t.loadPitch, t.decivoltsLow, t.celsius);
        Serial.printf(KOKO_FIRMWARE_LABEL " servo move yaw=%d..%d pitch=%d..%d woke_ms=%u lag=%d stack=%u\n", move->from.yaw, move->to.yaw,
            move->from.pitch, move->to.pitch, static_cast<unsigned>(move->wokeMs), move->lag, move->stackFree);
        Serial.printf(KOKO_FIRMWARE_LABEL " servo power failed_reg=%02x got=%02x errors=%u tries=%u line=%u sent=%u answered=%u\n",
            p.reg, p.got, p.errors, p.slowest, l.opened ? 1u : 0u, l.sent, l.answered);
        for (unsigned i = 0; i < 2; ++i) {
            const auto& r = move->servo[i];
            Serial.printf(KOKO_FIRMWARE_LABEL " servo id=%u good=%u missing=%u raw=%d..%d first=%d last=%d dv=%d..%d c=%d load=%d current=%d errors=%02x\n",
                i + 1, r.good, r.missing, r.low, r.high, r.first, r.last, r.decivoltsLow, r.decivoltsHigh, r.celsius, r.load, r.current, r.errors);
        }
    }
    constexpr auto internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    const auto& faults = pump->client().core().faults();
    Serial.printf(KOKO_FIRMWARE_LABEL " caps head=%u camera=%u indicator=%u fault_head=%u fault_camera=%u internal=%u largest=%u lowest=%u media_refused=%u camera_refused=%u stack_loop=%u stack_cam=%u stack_media=%u head_local=%u review_armed=%u review_tap=%u\n",
        pump->client().core().granted(Capability::headTouch) ? 1u : 0u, pump->client().core().granted(Capability::camera) ? 1u : 0u,
        pump->indicator() ? 1u : 0u, static_cast<unsigned>(faults[slot(Capability::headTouch)]),
        static_cast<unsigned>(faults[slot(Capability::camera)]), static_cast<unsigned>(heap_caps_get_free_size(internal)),
        static_cast<unsigned>(heap_caps_get_largest_free_block(internal)),
        static_cast<unsigned>(heap_caps_get_minimum_free_size(internal)), h3::mediaHeapRefusals.load(), h3::cameraHeapRefusals.load(),
        static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)), h3::cameraStackFree(), h3::mediaStackFree(),
        head.failed() ? 0u : 1u, pump->armed() ? 1u : 0u, pump->tapSeen() ? 1u : 0u);
    const auto& photo = cameraSlot.exposure();
    Serial.printf(KOKO_FIRMWARE_LABEL " photo frames=%u luma_first=%u luma_last=%u settle_ms=%u\n",
        photo.frames.load(), photo.first.load(), photo.last.load(), photo.settleMs.load());
    printRail();
}
}

// The image is permanently read-only at runtime, even when its slot is VALID.
// A pending candidate can only become VALID via the separately reviewed PC tool.
extern "C" bool koko_review_start(const Provision* p) {
    if (!ready || lifecycle.state() != State::window || !p || boot != Uuid{} || started || !lifecycle.provisioned(now())) return false;
    device = p->deviceId; boot = p->bootId;
    if (!koko_network_worker_start_stable(p)) { device = {}; boot = {}; return false; }
    started = true;
    // Neither task exists on a locked boot. A missing one only refuses captures.
    if (!pump->lockedOut()) {
        if (KOKO_H3_CAMERA && !h3::startCameraTask(cameraSlot, busGate, frameBuffer, cameraFrameBytes))
            pump->reportFault(Capability::camera, FaultReason::initFailed, now());
        if (KOKO_H3_CAMERA && !h3::startMediaTask(*p, mediaLink)) Serial.println(KOKO_FIRMWARE_LABEL " MEDIA UNAVAILABLE");
    }
    return true;
}
void setup() {
    // Reports must never hold up touch, Stop or the session. A PC that keeps USB
    // connected but stops reading would otherwise block each write for seconds.
    Serial.setTxBufferSize(4096); // one full report
    Serial.setTxTimeoutMs(0);
    Serial.begin(115200);
    Serial.println(KOKO_FIRMWARE_LABEL " STAGE 2 CANDIDATE - NOT APPROVED");
    ota = h3::inspectSlots();
    if (!koko_radio_startup_blocked() || ota == koko::h1::Review::blocked) {
        Serial.println(KOKO_FIRMWARE_LABEL " BLOCKED: unexpected OTA metadata or missing flash guard"); return;
    }
    // Read the motor rail before anything on the shared bus is written.
    rail.busReleased = h3::readRailBeforeDisplay(busGate, rail.before);
    if (screen.begin() != h3::DisplayResult::ok) {
        Serial.println(KOKO_FIRMWARE_LABEL " BLOCKED: display or touch mismatch"); return;
    }
    canvas.setColorDepth(16);
    if (!canvas.createSprite(320, 240) || ESP.getFreePsram() == 0) {
        Serial.println(KOKO_FIRMWARE_LABEL " BLOCKED: canvas or PSRAM unavailable"); return;
    }
    if (KOKO_H3_CAMERA) frameBuffer = static_cast<std::uint8_t*>(heap_caps_calloc(1, cameraFrameBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    pump.emplace(*koko_network_pipe(), cameraSlot, mediaLink, frameBuffer, frameBuffer ? cameraFrameBytes : 0);
    auto stamp = now();
    animation = koko::studio::Animation(stamp, millis() ^ 0x73a129b5u);
    render(stamp);
    if (rail.before.verdict == h3::RailVerdict::on) rail.switchedOff = h3::cutHeadPower(busGate);
    h3::readRailAfterDisplay(busGate, rail.after);
    if (!rail.allowed()) pump->lockOut(now());
    stamp = now();
    lcd = koko::FaceState(millis());
    lifecycle.begin(ota == koko::h1::Review::trial, stamp);
    ready = true; render(stamp);
    printRail();
    Serial.println(ota == koko::h1::Review::trial ?
        KOKO_FIRMWARE_LABEL " PENDING; TAP LCD OR HOLD 2S RELEASE TO PAIR; PC REVIEW REQUIRED" :
        KOKO_FIRMWARE_LABEL " VALID; TAP LCD OR HOLD 2S RELEASE TO PAIR");
}
void loop() {
    if (!ready) { delay(100); return; }
    const auto stamp = now();
    const bool raw = lcdSample.read(screen);
    lcd.update(millis(), raw);
    const auto action = koko_radio_denies() != 0 ? lifecycle.fail() : lifecycle.sample(stamp, raw, lcd.stablePressed());
    if (action == Action::localStop || action == Action::faultStop) {
        const bool eligible = action == Action::localStop && lifecycle.pending() && started &&
            stamp >= lastPump && stamp - lastPump < 250 && pump->reviewPassed() && koko_radio_denies() == 0;
        stopped(eligible);
    } else if (action == Action::openWindow) openWindow();
    if (lifecycle.state() == State::window && packet.expired(stamp)) stopped(false);
    for (unsigned i = 0; i < 128 && Serial.available(); ++i) {
        const int c = Serial.read();
        if (c < 0) break;
        if (lifecycle.state() != State::window) continue;
        const auto result = packet.feed(static_cast<unsigned char>(c), now(), provision);
        if (result == ProvisionPacket::Result::waiting) continue;
        const bool ok = result == ProvisionPacket::Result::accepted && koko_review_start(&provision);
        wipeBytes(&provision, sizeof provision);
        if (ok) Serial.println(KOKO_FIRMWARE_LABEL " PROVISION ACCEPTED; WIFI STARTING");
        else stopped(false);
    }
    if (lifecycle.state() == State::running && std::strcmp(koko_network_phase(), "STOPPED") == 0) stopped(false);

    const bool running = lifecycle.state() == State::running;
    Uuid tap{};
    if (running && action == Action::networkTap && eventSeq != UINT32_MAX) tap = nextEvent();
    // KoKo looks around by itself, also without the PC. Holding the screen or Stop in Studio ends that.
    // Any touch or photo ends a move, and the wait for the next one starts again.
    const bool still = raw || lcd.stablePressed() || head.touching() || pump->indicator();
    using Mode = h3::Aliveness::Mode;
    alive = aliveness.step({lifecycle.state() == State::locked ? Mode::alone : running ? Mode::paired : Mode::still,
                            ota == koko::h1::Review::trial, action == Action::offlineTap, pump->connected(),
                            pump->armed() && pump->idleMotionGranted()}) &&
        !pump->lockedOut() && pump->client().core().faults()[slot(Capability::idleMotion)] == FaultReason::none && koko_radio_denies() == 0;
    const auto random = [] { return esp_random() / 4294967296.0; };
    if (still) lastStill = stamp;
    if (!alive) wish.reset();
    const bool movable = alive && !still;
    // Waking up: the hand goes away first.
    if (wish && movable && stamp - lastStill >= 800 && !h3::headMoving()) {
        h3::startHeadMove(busGate, *wish, 150);
        wish.reset();
    }
    // Petted: a small slow lift into the hand, at most to the top of the looks. The screen, a photo and Stop still end it.
    const bool pettable = alive && !raw && !lcd.stablePressed() && !pump->indicator();
    leaning = leaning && h3::headMoving();
    const int room = std::min(70, h3::idleLimits.pitchHigh - h3::headPose().pitch);
    if (petting.step(stamp, head.touching(), head.stroked(), pettable && !h3::headMoving()) && room >= 20) {
        leaning = h3::startHeadMove(busGate, {0, room}, 120, true);
        leans += leaning;
    }
    const auto nod = drowsy.step(stamp, rest.stage() == h3::Rest::Stage::resting, random);
    if (nod != h3::Drowsy::Nod::none && movable && !h3::headMoving()) {
        const bool lift = nod == h3::Drowsy::Nod::lift;
        const auto from = h3::headPose();
        const int pitch = (lift ? 130 : 70) + static_cast<int>(random() * 30);
        h3::startHeadMove(busGate, {from.yaw, pitch}, lift ? 200 : from.pitch - pitch > 100 ? 150 : 70);
    }
    const bool lively = movable && !wish && rest.stage() == h3::Rest::Stage::awake;
    h3::HeadPose look;
    if (idleHead.step(static_cast<std::uint32_t>(stamp), lively, h3::headMoving(), h3::headPose(), random, look))
        h3::startHeadMove(busGate, look, h3::idle_speed(h3::headPose(), look, random()));
    h3::serveHeadMove(movable || (leaning && pettable));
    // The memory of the move comes back a little after its end, and the camera needs it.
    if (h3::headMoving()) lastMoving = stamp;
    pump->holdCamera(lastMoving && stamp - lastMoving < 200);
    // A head turned too far by hand is no defect: the next look tries again.
    if (const auto fault = h3::takeHeadFault(); fault != h3::HeadFault::none && fault != h3::HeadFault::range &&
        !pump->reportFault(Capability::idleMotion, h3::fault_reason(fault), now())) pump->halt(now(), submit);
    h3::HeadTap headTap;
    h3::HeadTouchEvent touch;
    // A stopped robot reads no head sensor. An unsafe rail reading keeps it off too.
    const bool localHead = lifecycle.state() != State::stopped && !pump->lockedOut();
    switch (head.step(millis(), localHead, running && pump->headTouchGranted(), touch)) {
    case h3::HeadControl::Result::touched:
        if (eventSeq != UINT32_MAX) headTap = {nextEvent(), touch.zone, touch.held_ms};
        break;
    case h3::HeadControl::Result::setupFailed:
        if (!pump->reportFault(Capability::headTouch, FaultReason::initFailed, now())) pump->halt(now(), submit);
        break;
    case h3::HeadControl::Result::readFailed:
        if (!pump->reportFault(Capability::headTouch, FaultReason::hardware, now())) pump->halt(now(), submit);
        break;
    case h3::HeadControl::Result::none: break;
    }
    // Every pass, also offline and after a stop: the camera drain and its
    // indicator outlive the session.
    const bool pumped = pump->step(now, submit, showIndicator, device, boot, ESP.getFreeHeap(), ESP.getFreePsram(),
                                   tap != Uuid{} ? &tap : nullptr, headTap.event != Uuid{} ? &headTap : nullptr);
    if (pumped && running) {
        lastPump = now();
        const auto remaining = pump->displayRemaining(lastPump);
        naturalEnd = remaining ? lastPump + remaining : 0;
    }
    // Before the reaction, so that a touch smiles right after waking up.
    const bool local = lifecycle.state() == State::locked || (lifecycle.state() == State::running && !pump->quiet());
    const bool shown = hostDrew || pump->displayRemaining(now()) > 0;
    const bool company = lcd.stablePressed() || head.touching() || pump->indicator() || shown || (alive && !wasAlive);
    hostDrew = false;
    wasAlive = alive;
    const auto change = rest.step(now(), local, company, ota == koko::h1::Review::trial ? h3::Rest::trial : h3::Rest::usual);
    if (change == h3::Rest::Change::slept) { show(Expression::sleepy); wish = asleepPose; }
    if (change == h3::Rest::Change::woke) { if (!shown) show(Expression::neutral); wish = h3::IdleHead::home; }
    h3::LocalReaction::Input input;
    input.allowed = local;
    input.hostBusy = pump->displayRemaining(now()) > 0;
    input.lcd = lcd.stablePressed();
    input.head = head.touching();
    input.stroke = head.stroked();
    reaction.step(now(), input, [](Expression pose) { show(pose); });
    if (reaction.until()) naturalEnd = reaction.until();
    const auto next = now();
    if (next - lastRender >= 40) render(next);
    if (next - lastReport >= 2000) { lastReport = next; report(next, raw); }
    delay(5);
}
