#pragma once
// Staged beside the h3-stable .cpp files, like the h2-stable sources.
#include "h3-stable/CameraWorker.hpp"
#include "h3-stable/MediaLink.hpp"
#include "h3-review/HeadDrive.hpp"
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
// One yaw move with motor power only during the move. Call serveHeadMove
// on every loop pass: it carries Stop and is the watchdog.
struct ServoLine { bool opened = false; unsigned sent = 0, answered = 0, bytes = 0; std::array<std::uint8_t, 12> last{}; };
struct HeadReport {
    const char* result = "idle"; // done, stopped, dropped, memory or a fault name
    HeadPose from{}, to{};
    ServoReading servo[2]{};
    std::uint32_t wokeMs = 0;
    int lag = 0;
    ServoLine line{};
    PowerTrace power{};
    unsigned stackFree = 0;
};
bool startHeadMove(SharedBusGate& gate);
void serveHeadMove(bool allowed);
bool headMoving();               // no photo while true
unsigned headMoves();            // started in this boot
unsigned headMovesFinished();
const HeadReport* headReport();  // the last move, null while moving
// Numbers only. Separate from the control connection.
extern radio::Diagnostics mediaDiagnostics;
extern std::atomic<unsigned> mediaHeapRefusals, cameraHeapRefusals;
}
