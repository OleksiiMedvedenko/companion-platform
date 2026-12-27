# H3 stage 2 independent review (2026-12-26)

Reviewed `a20fbfd..4e40714`. **Verdict: do not propose this image for a first flash yet.**
No path that powers the servo rail or moves a servo was found. This is source and
binary evidence; nothing ran on hardware.

**Update after 2.10a2 (2026-12-27):** both variants were rebuilt with contract revision
`64a6246c` and pass the stricter audit. App SHA256: with camera `da07bb3d…d84b`, without
camera `4e415c3f…742c`. They start only from OTA0 beside H2.13. Still not approved for flashing and not tested on hardware.

**Update after 3.2a2 (2026-12-27):** rebuilt with the local touch reaction. App SHA256: with
camera `08ba6e15…4d0b`, without camera `ea220bd4…9437`. Two identical builds each, audit
PASS. In the audit only the pinned name of `HeadControl::step` changed, because it got a
parameter; the allowed callers are the same. The author reviewed this change, not a second
reviewer. Not on the robot.

**Update for 3.2b2 (2026-12-27):** app SHA256 with camera `5da61fff…c821`, without camera
`07c4270b…0967`. Two identical builds each, audit PASS with unchanged rules. The trial gate
still needs the display armed, a tap and a Studio Stop in one session, but the result is now
remembered until the restart. Reviewed by the author only.

**Update for 3.2b3 and 3.2c (2026-12-27):** app SHA256 with camera `b1b0d62f…fb5c`, without
camera `266bab3a…d901`. Two identical builds each, audit PASS with unchanged rules. The camera
settles for 1.5 s before a photo, hearts need a stroke, and the serial `photo` line shows only
frame count, mean brightness and time. Reviewed by the author only. Not approved for a device.

Limits that stay: the camera memory reserve (16 KB) is provisional; a dark panel cannot
be detected by software, so the operator must see the red dot during a capture (L2).

## Open findings

| ID | Finding | Task |
|---|---|---|
| F1 | Camera needs one internal DMA block (about 30,720 bytes) and a 4 KB stack after media TLS. Nothing checks this first. A failed init latches until reboot, and a reboot during a trial is expected to start factory firmware. Refuse before `esp_camera_init`, without a latched fault | done (2.8a) |
| L1 | Capture may be refused as `mediaUnavailable` right after media connects. Poll faster in the hello stage; handle media events before control input, Stop first | done (2.8c) |
| L2 | `M5DisplayAdapter::present()` always returns true, so "indicator cannot be drawn" is unreachable. Detect it or document the limit | done (2.8) |
| L6 | The last photo chunk stays in `ChunkPump` and `MediaSocket` buffers. Wipe it | done (2.8b) |
| L7 | The media task may read radio state while the network worker is torn down. Quiesce media first, without delaying Stop | done (2.8d) |
| L3 | `Build-KoKoH3-LinkReview.py` audits a listing with 2,354 undecoded words. Reuse the strip step of the Stable script. A manual rerun on a stripped listing passed | done (2.8) |
| L4 | The Stable audit does not check I2C device addresses or all transfer functions. Callers were checked by hand | done (2.8) |
| F2 | Studio could report "stopped" before the robot acknowledged Stop, or with a camera fault. Fixed in the Host and Studio | done (2.9) |
| L8 | After a failed camera init or deinit Studio advises retrying, but only a restart helps | done (2.9b) |
| B1 | No H3 preflight, install or accept tool | 2.10 |
| B2 | The return tool is locked (`REVIEWED_FOR_DEVICE = False`) and unrehearsed. Offline it accepts the reviewed image | 2.10, 2.11 |
| B3 | `scripts/provision-h2-trial.py` does not accept `H3` | 2.10 |
| B4 | Any reset of a pending trial is expected to boot factory firmware, which powers the servo rail. Owner decision needed | 2.10, owner |
| B5 | Contract freeze rule was contradictory. Resolved: a pinned candidate may be used in supervised trials | done |
| L5 | LCD hold-to-stop is not sampled during camera init and deinit: estimated 0.3–0.4 s, a few seconds or more on a stuck bus. Remote Stop still works. Put it in the trial instructions | 2.10 |

## Found sound

One gate covers all users of the internal I2C port. Camera deinit leaves the shared
bus alone. All Stop paths use the same cancel code before the ACK. The H2.13 OTA,
flash guard, no-rearm and TLS behavior is kept.

## Not known without the device

Free heap and fragmentation, stack use, camera timing and color order, rail register
answers and voltage, panic and rollback behavior, I2C under load.
