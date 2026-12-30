// H3 STAGE 2 CANDIDATE - NOT APPROVED. H2.13 behavior plus head touch, camera, head moves and a face led by the hub.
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
#include "KoKoH1/src/StudioSpeech.hpp"
#include "KoKoH1/src/FaceState.hpp"
#include "ProvisionPacket.hpp"
#include "StableLifecycle.hpp"
#include "StableTasks.hpp"
#include "h3-review/M5DisplayAdapter.hpp"
#include "h3-stable/Aliveness.hpp"
#include "h3-stable/CapabilityPump.hpp"
#include "h3-stable/Drowsy.hpp"
#include "h3-stable/HubMove.hpp"
#include "h3-stable/InternalBus.hpp"
#include "h3-stable/LocalInputs.hpp"
#include "h3-stable/LocalReaction.hpp"
#include "h3-stable/Petting.hpp"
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
bool asleep() { return rest.stage() == h3::Rest::Stage::asleep; }
h3::Drowsy drowsy;
h3::Petting petting;
h3::PetTaste taste;
h3::RealTouch realTouch;
h3::TouchLog touchLog;
unsigned wakes = 0;
std::uint32_t wokeAt = 0;
char wokeBy = '-'; // H head, L screen, C camera or pairing, P the PC, O allowed again
bool leaning = false; // the one move that goes on under a hand
bool answering = false; // it answers a stroke, not only waits for one
bool hubMove = false; // a named move runs. It ends every move of the robot itself
bool steered = false; // the joystick of Studio leads the head
Expression lowered = Expression::neutral; // sad: the head hangs a little; crying: it also turns away
std::optional<Expression> gesture; // the face of a running yes or no
MoveState moveKind = MoveState::none;
bool talking = false; // the PC speaks now, so the mouth moves
koko::studio::Speech speech;
Expression shown = Expression::neutral;
PoseSource shownBy = PoseSource::own;
unsigned steers = 0, pets[8]{}, buzz = 0; // pets: how each kind of petting was answered; buzz: size of the last vibration
h3::TurnAway turnAway;
bool turnedAway = false; // offended: the head looks away until it forgives
bool turning = false; // it turns away now, also under a hand
int wishSpeed = 150;
unsigned leans = 0, talks = 0, named = 0; // named: one bit for each kind of move finished
HeadAction hubAction = HeadAction::none;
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
double chance() { return esp_random() / 4294967296.0; }
void dot(double x, double y, double r, std::uint32_t color) {
    canvas.fillCircle(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)), static_cast<int>(std::lround(r)), koko::studio::rgb565(color));
}
struct Drawing { koko::studio::Frame frame{}; koko::studio::FaceBuffers buffers; };
Drawing* drawing = nullptr; // in PSRAM: the camera needs the internal memory
// Sampling and painting stay apart, so that their buffers never share the small stack of the main loop.
[[gnu::noinline]] void sampleFace(koko::studio::Frame& frame, std::uint64_t stamp) {
    frame = animation.sampleFrame(stamp);
    if (naturalEnd) frame = koko::studio::fadeToNeutral(frame, stamp < naturalEnd ? naturalEnd - stamp : 0);
    if (rest.stage() != h3::Rest::Stage::awake) h3::drowsy_face(frame, drowsy.lids(stamp));
}
[[gnu::noinline]] void paintPlain(const koko::studio::Frame& frame) {
    koko::studio::draw(frame, dot);
    koko::studio::drawExpressionEffects(frame, dot);
}
[[gnu::noinline]] void paintFace(const koko::studio::Frame& frame, const koko::studio::Mouth& mouth, bool soft) {
    koko::studio::drawFace(drawing->buffers, frame, mouth, talking, soft, dot, [](int x, int y, int w, std::uint32_t color) {
        canvas.drawFastHLine(x, y, w, koko::studio::rgb565(color));
    });
}
bool render(std::uint64_t stamp) {
    canvas.fillSprite(koko::studio::rgb565(koko::studio::background));
    auto& frame = drawing->frame;
    sampleFace(frame, stamp);
    const Look look = pump ? pump->look() : Look{};
    frame.color = look.color;
    const auto& mouth = speech.step(static_cast<double>(stamp), talking, chance);
    if (talking || look.soft || mouth.bubble > 0) paintFace(frame, mouth, look.soft); else paintPlain(frame);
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
bool show(Expression pose, PoseSource by = PoseSource::own) {
    if (!ready) return false;
    shown = pose;
    shownBy = pose == Expression::neutral ? PoseSource::own : by;
    const auto stamp = now();
    naturalEnd = 0;
    if (pose == Expression::neutral) animation.cut(pose, stamp);
    else animation.change(pose, stamp);
    render(stamp);
    return true;
}
bool submit(Expression pose) {
    hostDrew = true;
    if (pump && pump->talking(now())) return true; // the scene goes first and has its own pose
    return (pose == Expression::neutral || lifecycle.state() == State::running) && show(pose, PoseSource::hub);
}
// The voice of the PC began, changed its pose or ended.
void followScene(bool running) {
    const bool speaks = running && pump->talking(now());
    const auto pose = gesture && pump->talkPose() == Expression::neutral ? *gesture : pump->talkPose();
    talks += speaks && !talking;
    if (speaks && (!talking || pose != shown)) {
        animation.change(pose, now());
        shown = pose;
    } else if (!speaks && talking && !pump->displayRemaining(now())) {
        if (pump->armed()) { animation.change(Expression::neutral, now()); shown = Expression::neutral; }
        else show(Expression::neutral); // Stop never fades
    }
    if (speaks) { naturalEnd = 0; shownBy = PoseSource::hub; }
    else if (shown == Expression::neutral) shownBy = PoseSource::own;
    talking = speaks;
}
// Yes with a glad face, no with a doubtful one. Another expression of the PC stays.
void followGesture() {
    const bool on = hubMove && (hubAction == HeadAction::nod || hubAction == HeadAction::shake);
    if (on && !gesture && shown == Expression::neutral) {
        gesture = hubAction == HeadAction::nod ? Expression::happy : Expression::skeptical;
        if (!talking) { animation.change(*gesture, now()); shown = *gesture; }
        shownBy = PoseSource::hub;
    } else if (!on && gesture) {
        const bool mine = shown == *gesture && !talking;
        gesture.reset();
        if (mine && pump->armed()) { animation.change(Expression::neutral, now()); shown = Expression::neutral; }
        else if (mine) show(Expression::neutral);
    }
}
// Offended by petting: the face stays so until it forgives. Everything else goes first.
void followSulk(bool on, bool allowed) {
    if (on) {
        const auto face = taste.sulk(now());
        const bool cools = shownBy == PoseSource::own && shown == Expression::angry && face != shown;
        if ((shown != Expression::neutral && !cools) || talking || gesture) return;
        shown = face;
        animation.change(shown, now());
    } else if (shownBy == PoseSource::own && (shown == Expression::offended || shown == Expression::angry)) {
        if (!allowed) { show(Expression::neutral); return; } // Stop never fades
        animation.change(Expression::neutral, now());
        shown = Expression::neutral;
    }
}
[[gnu::always_inline]] inline void startMove(const h3::HeadPath& path, MoveState kind) { if (h3::startHeadMove(busGate, path)) moveKind = kind; }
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
    Serial.printf(KOKO_FIRMWARE_LABEL " hub color=%06lx talks=%u named=%02x steers=%u mood=%d pets=%u/%u/%u/%u/%u/%u/%u/%u feel=%u buzz=%u\n",
        static_cast<unsigned long>(pump->look().color), talks, named, steers, pump->mood(), pets[0], pets[1], pets[2], pets[3], pets[4], pets[5], pets[6], pets[7],
        static_cast<unsigned>(taste.feeling()), buzz);
    Serial.printf(KOKO_FIRMWARE_LABEL " wakes=%u by=%c at=%lu touches=%u", wakes, wokeBy, static_cast<unsigned long>(wokeAt), touchLog.count());
    for (unsigned i = 0; i < touchLog.count() && i + 1 < h3::TouchLog::size; ++i) {
        const auto& touch = touchLog.last(i);
        Serial.printf(" %lu/%lu%s%s", static_cast<unsigned long>(touch.at), static_cast<unsigned long>(touch.ms), touch.stroke ? "s" : "", touch.moving ? "m" : "");
    }
    Serial.println();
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
    Serial.printf(KOKO_FIRMWARE_LABEL " view pictures=%u bytes=%u encode_ms=%u longest_ms=%u skipped=%u\n", photo.pictures.load(),
        photo.bytes.load(), photo.encodeMs.load(), photo.longestMs.load(), photo.skipped.load());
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
    if (void* memory = heap_caps_malloc(sizeof(Drawing), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) drawing = new (memory) Drawing;
    if (!drawing || !canvas.createSprite(320, 240) || ESP.getFreePsram() == 0) {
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
    // Companion looks around by itself, also without the PC. Holding the screen or Stop in Studio ends that.
    // Any touch or photo ends a move, and the wait for the next one starts again.
    const bool still = raw || lcd.stablePressed() || head.touching() || pump->shooting();
    using Mode = h3::Aliveness::Mode;
    alive = aliveness.step({lifecycle.state() == State::locked ? Mode::alone : running ? Mode::paired : Mode::still,
                            ota == koko::h1::Review::trial, action == Action::offlineTap, pump->connected(),
                            pump->armed() && pump->idleMotionGranted()}) &&
        !pump->lockedOut() && pump->client().core().faults()[slot(Capability::idleMotion)] == FaultReason::none && koko_radio_denies() == 0;
    const auto random = chance;
    const bool pushed = running && pump->steering(stamp) && !pump->lockedOut();
    const bool hubFirst = hubMove || steered || pushed || (running && pump->moveWaiting());
    if (hubFirst || !alive) { wish.reset(); wishSpeed = 150; }
    if (still) lastStill = stamp;
    const bool movable = alive && !still && !hubFirst;
    // Waking up: the hand goes away first.
    if (wish && movable && stamp - lastStill >= 800 && !h3::headMoving()) {
        startMove(h3::path_to(*wish, wishSpeed), MoveState::drowsy);
        wish.reset();
        wishSpeed = 150;
    }
    // Sad: the head hangs, crying turns it away too. It comes up again slowly afterwards.
    const auto low = shownBy == PoseSource::hub && (shown == Expression::sad || shown == Expression::crying) ? shown : Expression::neutral;
    if (low != lowered && alive && !hubFirst) {
        lowered = low;
        const int yaw = h3::headPose().yaw, away = yaw > 0 ? -300 : 300;
        wish = low == Expression::neutral ? h3::IdleHead::home
            : h3::idleLimits.clamp({low == Expression::crying ? away : yaw, h3::idleLimits.pitchLow});
    }
    // Petted: into the hand, every time a little different. The screen, a photo and Stop still end it.
    const bool felt = realTouch.felt(asleep()), stroked = felt && head.stroked();
    taste.step(stamp, felt, stroked, pump->mood(), random);
    const bool pettable = alive && !hubFirst && !raw && !lcd.stablePressed() && !pump->shooting();
    leaning = leaning && h3::headMoving();
    if (answering && !h3::headMoving()) {
        answering = false;
        if (!h3::headArrived()) petting.missed();
    }
    // Offended: turns away when the anger is over, and back when it forgives.
    const bool away = taste.turned(stamp) && rest.stage() == h3::Rest::Stage::awake;
    turning = turning && h3::headMoving();
    if (const auto to = turnAway.step(stamp, away, pettable && !h3::headMoving(), h3::headPose(), random)) {
        auto path = h3::path_to(*to, 300);
        path.gentle = true;
        startMove(path, MoveState::pet);
        turning = h3::headMoving();
    }
    const bool leaves = turnAway.pending();
    if (leaves) wish.reset();
    const auto petted = petting.step(stamp, felt, stroked, alive, pettable && !leaves && (!h3::headMoving() || h3::headWaiting()));
    if (petted == h3::Petting::Answer::lift) ++pets[static_cast<unsigned>(taste.reply())];
    if (petted == h3::Petting::Answer::lift && h3::headWaiting()) { h3::goHead(); ++leans; answering = true; }
    else if (petted != h3::Petting::Answer::none) {
        auto path = taste.path(random);
        if (path.buzz) buzz = static_cast<unsigned>(path.buzz);
        path.wait = petted == h3::Petting::Answer::wake;
        if (path.count) startMove(path, MoveState::pet);
        leaning = h3::headMoving();
        leans += leaning && !path.wait;
        answering = leaning && !path.wait;
        if (!leaning && !path.wait && path.count) petting.missed();
    }
    if (away != turnedAway && alive && !hubFirst) {
        turnedAway = away;
        if (!away) { wish = h3::IdleHead::home; wishSpeed = 180; }
    }
    const auto nod = drowsy.step(stamp, rest.stage() == h3::Rest::Stage::resting, random);
    if (nod != h3::Drowsy::Nod::none && movable && !h3::headMoving()) {
        const bool lift = nod == h3::Drowsy::Nod::lift;
        const auto from = h3::headPose();
        const double side = random() * 2 - 1;
        if (nod == h3::Drowsy::Nod::stir) { // the eyes open for a moment: a small sleepy look
            const h3::HeadPose near{from.yaw + static_cast<int>(side * 100) + (side < 0 ? -60 : 60), from.pitch + static_cast<int>(random() * 50)};
            startMove(h3::path_to(h3::idleLimits.clamp(near), 130), MoveState::drowsy);
        } else {
            const int pitch = (lift ? 130 : 70) + static_cast<int>(random() * 30);
            startMove(h3::path_to({from.yaw, pitch}, lift ? 200 : from.pitch - pitch > 100 ? 150 : 70), MoveState::drowsy);
        }
    }
    const bool lively = movable && !wish && lowered == Expression::neutral && taste.feeling() != h3::PetFeeling::offended && rest.stage() == h3::Rest::Stage::awake;
    h3::HeadPose look;
    if (idleHead.step(static_cast<std::uint32_t>(stamp), lively, h3::headMoving(), h3::headPose(), random, look))
        startMove(h3::path_to(look, h3::idle_speed(h3::headPose(), look, random())), MoveState::look);
    // The hub: starts as soon as the motors of the last own move are off again. A photo waits for its end.
    // The joystick: power comes with the first push, and goes when it rested for a while.
    const bool steerable = running && pump->steerable() && !pump->moveWaiting() && !raw && !lcd.stablePressed() && !pump->shooting() && !pump->lockedOut();
    if (pushed && steerable && !h3::headMoving()) {
        h3::HeadPath path;
        path.steer = true;
        startMove(path, MoveState::steer);
        steered = h3::headMoving();
        steers += steered;
    }
    if (steered) h3::steerHead(pushed ? h3::ownLeft * pump->stickYaw() : 0, pushed ? pump->stickPitch() : 0);
    if (running && pump->moveWaiting() && !h3::headMoving() && !pump->shooting() && !pump->lockedOut()) {
        hubAction = pump->order().action;
        startMove(h3::hub_path(pump->order()), moveState(hubAction));
        hubMove = h3::headMoving();
        if (hubMove && !pump->moveStarted(now())) pump->halt(now(), submit);
    }
    h3::serveHeadMove(hubMove ? pump->moveActive() : steered ? steerable : turning ? pettable : leaves && h3::headWaiting() ? false : movable || (leaning && pettable));
    if (hubMove && !h3::headMoving()) {
        hubMove = false;
        if (h3::headArrived()) named |= 1u << static_cast<unsigned>(hubAction);
        if (!pump->moveEnded(h3::headArrived() ? EndReason::completed : EndReason::hardware)) pump->halt(now(), submit);
    }
    if (!h3::headMoving()) { moveKind = MoveState::none; steered = false; }
    // The memory of the move comes back a little after its end, and the camera needs it.
    if (h3::headMoving()) lastMoving = stamp;
    pump->holdCamera(lastMoving && stamp - lastMoving < 200);
    // A head turned too far by hand is no defect: the next look tries again.
    if (const auto fault = h3::takeHeadFault(); fault != h3::HeadFault::none && fault != h3::HeadFault::range &&
        (!pump->reportFault(Capability::idleMotion, h3::fault_reason(fault), now()) ||
         !pump->reportFault(Capability::motion, h3::fault_reason(fault), now()))) pump->halt(now(), submit);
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
    realTouch.step(now(), head.touching());
    touchLog.step(millis(), head.touching(), head.stroked(), h3::headMoving());
    // Every pass, also offline and after a stop: the camera drain and its
    // indicator outlive the session.
    const bool pumped = pump->step(now, submit, showIndicator, device, boot, ESP.getFreeHeap(), ESP.getFreePsram(),
                                   tap != Uuid{} ? &tap : nullptr, headTap.event != Uuid{} ? &headTap : nullptr);
    if (pumped && running) {
        lastPump = now();
        const auto remaining = pump->displayRemaining(lastPump);
        naturalEnd = remaining ? lastPump + remaining : 0;
    }
    followGesture();
    followScene(running && pump->connected());
    // Before the reaction, so that a touch smiles right after waking up.
    const bool local = lifecycle.state() == State::locked || (lifecycle.state() == State::running && !pump->quiet());
    const bool led = hostDrew || talking || pump->displayRemaining(now()) > 0;
    const bool company = lcd.stablePressed() || realTouch.sure() || pump->indicator() || led || hubFirst || (alive && !wasAlive);
    hostDrew = false;
    wasAlive = alive;
    const auto change = rest.step(now(), local, company, ota == koko::h1::Review::trial ? h3::Rest::trial : h3::Rest::usual);
    if (change == h3::Rest::Change::slept) { show(Expression::sleepy); wish = asleepPose; }
    if (change == h3::Rest::Change::woke) {
        ++wakes; wokeAt = millis();
        wokeBy = realTouch.sure() ? 'H' : lcd.stablePressed() ? 'L' : pump->indicator() ? 'C' : led || hubFirst ? 'P' : alive ? 'O' : '-';
        if (!led) show(Expression::neutral);
        if (!hubFirst) wish = h3::IdleHead::home;
    }
    h3::LocalReaction::Input input;
    input.allowed = local;
    input.hostBusy = talking || pump->displayRemaining(now()) > 0;
    input.lcd = lcd.stablePressed();
    input.head = realTouch.felt(asleep());
    input.stroke = input.head && head.stroked();
    input.greet = taste.greet();
    input.fond = taste.fond();
    const bool sulks = local && taste.feeling() == h3::PetFeeling::offended && rest.stage() == h3::Rest::Stage::awake;
    reaction.step(now(), input, [sulks](Expression pose) {
        if (pose == Expression::neutral && sulks) show(taste.sulk(now()));
        else show(pose, PoseSource::touch);
    });
    if (reaction.until()) naturalEnd = sulks ? 0 : reaction.until(); // no way back to a calm face yet
    followSulk(sulks && !input.hostBusy, local);
    const DeviceState state{0, shown, shownBy, talking, static_cast<RestState>(rest.stage()), moveKind,
                            static_cast<Feeling>(taste.feeling()), taste.count()};
    if (!pump->report(state, now())) pump->halt(now(), submit);
    const auto next = now();
    if (next - lastRender >= 40) render(next);
    if (next - lastReport >= 2000) { lastReport = next; report(next, raw); }
    delay(5);
}
