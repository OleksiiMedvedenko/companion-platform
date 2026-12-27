#pragma once
// Staged beside the h3-stable .cpp files, like the h2-stable sources.
#include "h3-stable/CameraWorker.hpp"
#include "h3-stable/MediaLink.hpp"
#include "h3-review/ServoReview.hpp"
#include "NetworkDiagnostics.hpp"
#include "NetworkWorker.hpp"

namespace koko::h3 {
// Each task is created once per boot, after a local pairing.
bool startCameraTask(CameraSlot& slot, SharedBusGate& gate, std::uint8_t* frame, std::size_t size);
unsigned cameraStackFree();  // bytes never used, 0 before the start

// Copies address, token, CA and clock. The copy is wiped when the task ends.
bool startMediaTask(const radio::Provision& provision, MediaLink& link);
// End the session first (CapabilityPump::halt), so the link is already revoked.
void stopMediaTask();
bool mediaTaskQuiesced();    // also true when it never started
unsigned mediaStackFree();
// Motor power for about three seconds with torque off, once per boot. Call
// serveServoReview on every loop pass: it carries Stop and is the watchdog.
bool startServoReview(SharedBusGate& gate);
void serveServoReview(bool allowed);
bool servoReviewBusy();      // no photo while true
ServoResult servoReviewResult();
const ServoReading* servoReading(Servo servo); // null until it is over
struct ServoLine { bool opened = false; unsigned sent = 0, answered = 0, bytes = 0; std::array<std::uint8_t, 12> last{}; };
const ServoLine* servoLine();                    // both null until it is over
const PowerTrace* servoPowerTrace();
unsigned servoStackFree();
// Numbers only. Separate from the control connection.
extern radio::Diagnostics mediaDiagnostics;
extern std::atomic<unsigned> mediaHeapRefusals, cameraHeapRefusals;
}
