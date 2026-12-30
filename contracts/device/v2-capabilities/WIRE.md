# Device capability extension | CANDIDATE, not frozen

Extends the exact v1-expressions-long revision in `BASE.sha256` with head touch, camera, head motion, idle motion, speaker and microphone. Everything not mentioned here is [device/v1](../v1/WIRE.md) unchanged: endpoint, TLS and bearer authentication, one session, strict JSON of at most 4096 bytes, sequences, heartbeat anchor and lease, `gateway.control`, display commands and both `device.ack` forms. RGB is deferred (see ADR-0027).

## Negotiation

- Envelopes keep numeric `v: 1`. The exact `contractHash` selects this revision, as in H2.12 and H2.13. `REVISION.sha256` holds a candidate hash for PC tests and separately approved, supervised trial images. It changes with every edit until freeze, after the target measurements in ADR-0027. Every image and Host pair must use the same exact hash. The all-zero hash in fixtures must be rejected by every implementation.
- H2.9, H2.12 and H2.13 devices keep their hashes, frames and limits. The Host sends no frame from this extension to them. An older Host closes a new device with 1008.
- `capabilities` lists `lcd`, `lcdTouch`, then the compiled-in subset of `headTouch`, `camera`, `motion`, `idleMotion`, `speaker`, `microphone` in that order. **Advertised means compiled in. It never means enabled, calibrated or healthy.** An image omits what it does not contain.

## Grants

1. Every capability is disabled at boot and at the start of each session. An arm enables none of them.
2. `gateway.grant` enables one capability. The grant ID is its command ID. It needs the acknowledged arm, current generation, current anchor and remaining TTL. It never waits in a queue.
3. Only an explicit local operator action on the authenticated operator API, bound to the observed session, may create a grant. Touch, model output, startup, reconnect, an ACK and simulator routes cannot. The wire cannot prove origin, so the Host must enforce and test this.
4. The device deadline is `anchor send time + durationMs - (2000 - remainingMs) - 10 ms`. Transport delay shortens a grant. It expires at equality. A grant whose deadline is not in the future is `expired`, never `applied`. Maximum: 60 s for motion and microphone, 300 s for camera, head touch and speaker (proposed policy; the Host asks for 60 s for a snapshot and for 300 s only for a live view), 3600 s for idle motion, so that KoKo can stay lively while the owner is around.
5. One grant per capability. A new grant replaces an idle one and is `busy` during an operation. An open media connection stays valid after a replacement. The current Host does not replace, it disables first. A repeated grant ID is `duplicate` and does not extend anything.
6. All grants end on Stop, disarm, generation change, lease loss, session close, local hold-to-stop and reboot. Mute ends `motion`, `idleMotion`, `speaker` and `microphone` grants. Unmute does not restore them. `gateway.revoke` ends one grant. Expiry, revocation, fault or media loss also ends the running operation.

## Commands

`gateway.grant`, `gateway.recover`, `device.motion`, `device.capture`, `device.play` and `device.listen` use the H2.12 command envelope: ID, correlation ID, UTC issue time, `ttlMs` 2000, generation, `anchorSeq` and reduced `remainingMs`. The TTL limits the **start** of an action, not its length. IDs share the v1 session ledger of 256, without eviction. Commands other than grant and recover name their `grantId`. At most one media operation and one motion run at a time. There is no queue.

`gateway.revoke` and `device.release` only reduce activity. They have no TTL, are sent with control priority and never extend anything. A revoke for an old grant is `applied` and leaves a newer grant alone. Their ACK carries the device's current generation.

Order for every request: session, sequence and shape (failure closes), then `duplicate`, then the ID ledger (exhaustion closes), then:

- Grant, recover and commands: the table below, first match.
- Revoke: `unsupported`, else `applied`. Arm, generation, mute and faults do not matter.
- Release: `unsupported`, `notActive`, else `applied`.

`device.capabilityAck` is sent once per request. `applied` means the physical action began: movement command issued, capture started with the indicator visible, or first sample submitted. For grant, recover, revoke and release it means the state change is complete. `expired` and `duplicate` keep their v1 meaning. `rejected` carries one reason:

| Reason | Meaning |
|---|---|
| `unsupported` | Not advertised |
| `faulted` | Latched fault |
| `disarmed` | No current arm |
| `staleGeneration`, `staleAnchor` | Not the current generation or anchor |
| `muted` | Motion or audio while muted |
| `notCalibrated` | Motion or idle motion has no approved device calibration |
| `disabled` | No grant, other grant, expired or revoked |
| `mediaUnavailable` | No media connection |
| `busy` | Operation running, camera still draining, or not enough memory to start the camera now |
| `notActive`, `notFaulted` | Release or recover has no target. `notFaulted` precedes `busy` |

TTL and grant deadline are checked after the anchor and before `muted`. Recover skips `faulted`, `disarmed` and `muted`. A command that Stop, revoke, media loss or a fault (`faulted`) ends before it starts gets its only ACK as `rejected` and no End.

`device.capabilityEnd` follows exactly once after an applied motion, capture, play or listen while the session lives: `completed`, `canceled` or `failed` with a reason and the media byte count. After session loss there is no End and no replay.

The Host matches session, ID, correlation, generation and capability. Late ACKs change nothing.

- **No ACK in 2 s for grant, recover or a command:** the outcome is uncertain. Never resend. Revoke the grant at once. Only the revoke ACK clears the uncertainty, then a new operator grant is needed. An acknowledged Stop or a closed session also clears it, since both end every grant. The revoke names the grant in use, or the ID of the uncertain grant or recover itself.
- **No ACK in 2 s for revoke or release:** close the session, as v1 does for a control.
- **No End in time after `applied`:** the Host sends Stop. The limit is the operation maximum plus 2 s: live view the rest of its grant, microphone `maxMs`, speaker `totalBytes / 32` ms plus 500 ms, snapshot 10 s (provisional), motion 5 s (provisional).

## Capabilities

**Head touch.** One `device.headTouch` per debounced touch, sent on release, with zone 1–3 and `heldMs`. At most one per 2 s, matching the Host touch cooldown. Others are dropped, not queued. A touch held for 10 s is reported once and then ignored until release. Zone order and debounce are TBD from measurement. LCD and head touches share the v1 ledger of 256 per session. The 257th closes the session, as in the current Host. The event may feed the existing reaction policy. It cannot arm, grant or start any capability here.

**Motion.** `nod` (yes) or `shake` (no) with an amount, `turn` left or right with an amount, `center`. Amounts are `small` and `normal`, resolved by a device table. No angle, speed, torque, current, duration or servo ID on the wire. Limits live on the device: **range, speed, current and maximum move time are owner/calibration TBD**. Without an approved table every motion grant is `notCalibrated`. The device enforces its limits and a move timeout even if the Host is silent. No automatic centering after boot, Stop, fault or recovery. `turn` goes to an absolute named yaw target measured from the calibrated center, so repeating it does not move further. Left is the robot's own left. `turn` keeps pitch. `nod` keeps yaw and returns to its starting pitch, `shake` keeps pitch and returns to its starting yaw. Both are gestures of a conversation, so they may name the current `idleMotion` grant instead of a motion grant. They then end with that grant. `turn` and `center` need the motion grant. `center` moves both axes to the calibrated center.

**Idle motion.** A grant without commands. While it is active the device may make small, slow looks at irregular times that it chooses itself, inside the same approved limits as motion. The Host does not trigger, time or describe them, and the device only names them in `device.state`. It keeps still during a touch, a snapshot, the start of a live view and audio. A named motion replaces an idle look and is not `busy` because of it. A look that was not possible is dropped, not made up for. When the grant ends, a running look stops where it is, as in Stop. Never enabled by boot, arm, touch or a model.

**Camera, snapshot.** `device.capture` with the profile `qvgaRgb565` takes one snapshot: QVGA RGB565, rows top to bottom, high byte of each pixel first, exactly 153,600 bytes. Byte order needs a color check on the unit. No repeat or shutter sound. Each capture is an explicit operator request, never model-selected. Init must finish inside the 2 s ACK window. A grant does not initialize the camera, because capture probably starts at `esp_camera_init`. One operation runs in this order: indicator, init, `applied`, discard stale frames (count TBD), capture and copy, return the frame, deinit, finish the transfer, `completed`.

**Camera, live view.** `device.capture` with the profile `qvgaJpegView` keeps the camera on and sends QVGA JPEG pictures, one after the other, at most 65,536 bytes each. The device chooses their rate and leaves out pictures the connection cannot take; the newest one matters. It is one operation with one ACK, sent when the camera runs. It has no bound of its own and never ends with `completed`: a revoke, the end of the grant, Stop, a lost connection or a fault ends it, and its End has `mediaBytes` 0. The indicator stays on all the time. The head may move during the view, but the camera starts only while the motors are off.

**Speaker.** 16 kHz mono signed 16-bit little-endian PCM, declared `totalBytes`, at most 30 s. The device opens its buffer and sends `media.ready`. The Host sends up to 500 ms, then paces in real time. Playback starts at `min(16,000 bytes, totalBytes)`. The device buffer holds at most 1 s. Overflow or 500 ms of underrun, summed over the operation, fails it. After the final chunk an empty buffer means `completed`, not underrun. Volume is limited on the device, value TBD.

**Microphone.** Same format, explicit push-to-talk, 500–15,000 ms. `device.release` ends it normally. The bound ends it if the release is lost. Speaker and microphone exclude each other. No wake word or continuous listening.

The device draws a visible indicator before camera or microphone starts and keeps it until the sensor has stopped. For the camera, stopped means deinit succeeded and all buffers were returned. It does not prove that the sensor is unpowered. The Host cannot hide it. If it cannot be drawn, the camera latches a `hardware` fault and the request is `rejected` as `faulted`.

## Scene and state

`gateway.scene` is the wanted look, a snapshot like `gateway.control` and not a command: no ID, no ACK, no place in the ledger. `sceneRevision` starts at 1 in each session and rises by one; anything else closes the session. The Host sends it after the first heartbeat echo of a session and on changes, at most every 100 ms, and keeps only the newest one waiting.

- `color` (RGB as a number) and `style` are the appearance of the face. They need no arm, survive Stop and session loss, and are forgotten at reboot.
- `talking` means that the PC speaks now. The device moves the mouth by itself, keeps the eyes of `pose`, and draws no blush, hearts or wide smile meanwhile. No sound, text or loudness is on the wire. It is ignored without the current arm and generation; a late frame is not an error.
- Talking ends `holdMs` after the frame arrived. The Host repeats the scene while the voice goes on, so a lost PC cannot leave the mouth moving. `talking: false` ends it at once. So do Stop, a generation change, session loss, lease loss and local hold-to-stop.
- `mood` is the mood of Companion, 0 to 100. It only colors the robot's own answers: how it reacts to petting.
- `stickYaw` and `stickPitch` are a held joystick: 0 to 200, 100 is the middle, more than 100 is the robot's own left and up. They are a share of the device's own speed, not an angle. The head moves only with the current arm, generation and `motion` grant, inside the device's own range. An order ends 500 ms after the frame arrived, so the Host repeats the scene while the stick is held. It is no operation: no ID, ACK or End. A named motion, a snapshot, a touch of the screen and everything that ends the grant end it.
- While talking the scene wins over an expression, its expiry and local reactions. Afterwards the robot returns to its own life.

`device.state` tells what the robot really shows and does: `pose` and who chose it (`own`, `touch`, `hub`), `talking`, `rest`, the present `move` and the last `sceneRevision` it applied, 0 before the first. It is sent after the first heartbeat echo and on changes, at most every 500 ms. Only one waits in the outbox and it is encoded with the newest values. It is information: the Host never arms, grants or commands anything because of it. A `move` of the robot itself is `look`, `pet` or `drowsy`. `steer` is the joystick. `feeling` is how the petting feels to the robot: `pleased`, `enough`, `annoyed` or `offended`; it calms down by itself. `pets` counts the pettings since power on, so the Host can tell new ones. The Host may only change the mood and speak because of them.

The hub goes first: a named motion ends a look, a lean or a nod of drowsiness and starts when motor power is off again, inside its TTL. A named motion, a scene that talks and an expression wake the robot up.

## Media connection

- A second device-initiated WSS connection to `/device/v1/media` on the same listener, with the same TLS and bearer checks. The control connection still rejects binary with 1003.
- Opened only while a camera, speaker or microphone grant is active and closed when none is. `media.hello` binds session, device, boot, hash and an active `grantId`. `media.welcome` echoes all five. Any mismatch closes the media connection. A new media connection replaces the old one, and streams never move between connections. Timeout 2 s. One media connection per session. Text frames have their own exact sequence per direction.
- Binary messages are at most 4096 bytes with a 24-byte header: version `1`, kind (`1` snapshot, `2` speaker, `3` microphone, `4` live view), flags (bit 0 final), reserved `0`, big-endian uint32 chunk index from 0, 16-byte command ID. Payload is even, at most 4072 bytes for camera and 1280 bytes (40 ms) for audio. A live view may also have odd payloads. Its final flag ends one picture, and the index goes on through all pictures of the operation.
- Any wrong kind, direction, index, size, total or final flag, and any ID that never had a stream on this connection, closes the media connection. Snapshot and speaker finish exactly at the declared total. A picture of a live view above its limit closes the connection too. Microphone finishes at its final flag.
- **Late chunks.** In both directions, chunks of an operation that ended are validated as usual, then discarded, for 2 s after the receiver saw it end and never beyond its declared total or picture limit. Re-arm or a new grant does not revive the ID. Later chunks close the media connection.
- **End and media can arrive in either order.** For a snapshot and the microphone the Host succeeds only with `completed`, the final chunk and equal byte counts. If the final chunk is not there 2 s after `completed`, it discards the data and revokes the grant.
- Losing media fails the operation and ends media grants. The control session, display, touch and motion continue. Losing control closes media at once. Media traffic never renews the lease.
- Control and media have separate queues and tasks. Media never holds the control writer, the display owner or the shared-bus lease while waiting.

## Stop

Stop is `gateway.control` as in v1 and preempts everything. Before its ACK the device silences the speaker, discards audio, invalidates the capture, starts no further media chunk, starts no new motion and ends every grant. End messages follow the ACK.

- **Capture.** The result is void at once, even if the SDK still blocks in frame acquisition. The Stop ACK does not wait for the SDK. Until the camera has stopped, the indicator stays and camera grants and recovery are `busy`. This drain state survives session loss and ends only when the camera stops or at reboot. Exceeding the drain bound (10 s, provisional) latches a fault. A failed init or deinit may leave the sensor running, so both need a reboot. The Host discards partial data.
- **Microphone.** Buffers are wiped. Nothing is transcribed.
- **Servo.** The trajectory stops where it is, without a return to the center. The servo then releases torque and motor power is switched off (O-1, working decision of 2026-12-27, to be confirmed by the owner before the first motor trial; the unpowered head stays in place). The same applies to disconnect, fault, a lost grant and rest after a move. Maximum times are TBD from measurement.

Disconnect and lease loss do the same locally, without messages. Lease detection can take up to 6 s, so device move, capture and audio bounds apply independently.

## Faults

`device.fault` carries all latched faults in one frame, capability to enumerated reason. It is sent on each new fault and once after the first heartbeat echo of a session. A fault ends the operation and grant and blocks new ones. Only an operator `gateway.recover` clears it, except a boot safety lockout or a failed camera init or deinit, which last until reboot: requests stay `faulted` and recover is `busy`. Recovery needs a current session, generation and anchor but no arm, never energizes a motor or starts a capture, and leaves the capability disabled. Reboot starts from a fresh self-check because runtime flash writes stay forbidden.

## Send queue

The existing DevicePipe send ring has 4 slots and closes the session on overflow. Heartbeat, control ACK and display ACK enter it directly, at most one of each outstanding. All other frames, including LCD taps, wait in a bounded outbox of 17 and move **one at a time, only when the ring is empty**. Sequence numbers are assigned at that move. Three slots therefore stay free for direct frames.

The Host keeps at most one unanswered request and one unanswered revoke or release per capability. Worst case in the outbox: 12 ACKs, 2 Ends, 1 combined fault, 1 touch and 1 state, 17 entries. This device compiles in four capabilities, so 8 ACKs are its real limit. A touch is dropped if one is waiting. Stop during a move and a media operation gives a control ACK, two Ends and possibly a heartbeat: at most three frames in the ring at once. Outbox overflow closes the session.

## Privacy

Frames and audio live in bounded Host memory, are used for the requested action and are then dropped. No files. Logs, traces, status and errors contain only IDs, byte counts, durations and enumerated results, never payloads, hashes of payloads or transcripts. Access is owner only: whoever holds the local operator credential is the owner. There is no guest mode or role check in this revision.
