# H3 stage 2 independent review (2026-12-26)

Reviewed `a20fbfd..4e40714`. **Verdict: do not propose this image for a first flash yet.**
No path that powers the servo rail or moves a servo was found. This is source and
binary evidence; nothing ran on hardware.

The built files `KoKo-Temp/H3-stage2-*` carry contract revision `c27b5535`. The current
candidate is `be1e933a`, so the Host refuses that image. It must be rebuilt.

## Open findings

| ID | Finding | Task |
|---|---|---|
| F1 | Camera needs one internal DMA block (about 30,720 bytes) and a 4 KB stack after media TLS. Nothing checks this first. A failed init latches until reboot, and a reboot during a trial is expected to start factory firmware. Refuse before `esp_camera_init`, without a latched fault | done (2.8a), needs a target build |
| L1 | Capture may be refused as `mediaUnavailable` right after media connects. Poll faster in the hello stage; handle media events before control input, Stop first | done (2.8c) |
| L2 | `M5DisplayAdapter::present()` always returns true, so "indicator cannot be drawn" is unreachable. Detect it or document the limit | 2.8 |
| L6 | The last photo chunk stays in `ChunkPump` and `MediaSocket` buffers. Wipe it | done (2.8b) |
| L7 | The media task may read radio state while the network worker is torn down. Quiesce media first, without delaying Stop | done (2.8d), needs a target build |
| L3 | `Build-KoKoH3-LinkReview.py` audits a listing with 2,354 undecoded words. Reuse the strip step of the Stable script. A manual rerun on a stripped listing passed | 2.8 |
| L4 | The Stable audit does not check I2C device addresses or all transfer functions. Callers were checked by hand | 2.8 |
| F2 | Studio could report "stopped" before the robot acknowledged Stop, or with a camera fault. Fixed in the Host and Studio | done (2.9) |
| L8 | After a failed camera init or deinit Studio advises retrying, but only a restart helps | 2.9b |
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
