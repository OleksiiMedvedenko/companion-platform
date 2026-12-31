# H3 physical evidence

## Trial 3.1, display only, 2026-12-27 — ran clean

Variant `no-camera`, app SHA256 `4e415c3f…742c`, installed in OTA0 with owner approval.
It replaced factory 1.6.2; H2.13 in OTA1 was not written. All 16 MiB were read and
matched before and after the write. Private evidence: `KoKoBackup/h3-before-22zb9er4`,
`KoKoBackup/h3-trial-xphvuoey`, `KoKo-Temp/H3-trial-31.log`.

| Check | Result | Source |
|---|---|---|
| Long power press with USB connected | Turns the robot off | Owner |
| Face, all expressions, LCD taps, Stop | "Looks great", all steps done | Owner |
| Wi-Fi, TLS, session | 1 attempt, 1 session, 0 failures | Serial |
| Errors, guard denials, capability faults | 0 | Serial |
| Servo rail registers | Off before and after display start (`floating_low`) | Serial |
| LCD hold | Stopped, `review=READY` at 206 s | Serial |
| Internal heap connected | 151,680 free, 143,524 lowest, 106,484 largest block | Serial |
| Loop task stack | 2,316 bytes free at lowest | Serial |

**Accepted at 02:42 local time** with owner approval: only the 4 KB record was written, all
16 MiB matched, and H3 restarted as `ota=VALID` (`KoKoBackup/h3-trial-evj1wx_2`).

Not covered: camera, media link, head touch, sound, motors, a real crash or reset during
a trial, and the return to H2.13. The rail result is a register reading, not a voltage.

The first Host start failed because the gateway certificate had expired: it lasts 7 days.
The owner renewed the pairing; the new certificate ends 2027-01-03. Check the date before
each trial.

## Trial 3.2a, head touch, 2026-12-27 — passed

Installed H3 `no-camera`, no flash write. The owner approved the sensor setup writes.
Log: `KoKo-Temp/H3-trial-32a.log`.

| Check | Result | Source |
|---|---|---|
| Rail after a cold start on battery | Off, `capabilities=ALLOWED` | Serial |
| Sensor runs | 13, `fault_head=0`, no reconnect | Serial |
| Short touches | Zones 1, 3 and 2; 0.3, 0.3 and 0.6 s; smile each time | Owner |
| Long touch | Zone 1, 2.1 s; affection face with hearts | Owner |
| No touch | 30 s without a false event | Owner, serial |
| Rail during the test | Off in all 127 reports | Serial |
| Memory, loop stack | 143,528 lowest; 2,316 bytes free at lowest | Serial |

The zone order was open here; trial 3.2a3 below settled it. The 0.7 s limit between a tap
and petting fits these values.

## Trial 3.2a4, local touch reaction, 2026-12-27 — accepted

Variant `no-camera`, app SHA256 `ea220bd4…9437`, now permanent in OTA0 (`ota=VALID`) with
H2.13 as the fallback in OTA1. The owner approved each run. This was also the first real
return from H3 to H2.13: it worked twice. All 16 MiB matched after each of the five writes.

| Check | Result | Source |
|---|---|---|
| Short touch, 2 s touch, stroke, LCD tap without the PC | "Tests went great, the reaction is there" | Owner |
| The same with the PC, silent after Studio Stop | "Everything went well", no details given | Owner |
| Local head sensor | `head_local=1`, `fault_head=0` in every report | Serial |
| Servo rail | Off in every report | Serial |
| Memory, loop stack | 143,324 lowest; 2,316 bytes free at lowest | Serial |
| PC gone and back during the trial | 11 failed attempts, then connected without pairing | Serial |

The first run could not be accepted: `review` stayed `WAIT`. Claude's steps had left out
the LCD tap while armed. The gate needs, in one session: display armed, one LCD tap, Studio
Stop, then `review=HOLD_STOP`, and only then the 2 second hold. The second run did that.

An LCD tap with the PC gave a smile and then hearts, because the Host still answered with
a blush. The Host now answers with a smile (not yet seen on the robot).

Evidence: `KoKoBackup/h3-trial-083v_ult`, `-vzv3jc15`, `-snuhafq4`, `-4s0b6ou9`,
`-68g2grfs`; `KoKo-Temp/H3-trial-324a.log`, `H3-trial-324b.log`.

## Trial 3.2a3, touch zones, 2026-12-27 — passed

Installed H3 `no-camera` (`ea220bd4…9437`), no flash write. Zones and times as shown by
Studio and reported by the owner.

| Place | Zone | Held |
|---|---|---|
| Front, on the screen side | 3 | 0.5 s |
| Middle | 2 | 2.2 s |
| Back | 1 | 0.6 s |
| One stroke from front to back | 2 | 1.8 s |

The whole stroke was one touch of 1.8 s, so moving between zones did not end it. A stroke
reports only its strongest zone, not a direction. Studio stops after the first event, and
the owner did not count the face changes.

## Trial 3.2b, camera, 2026-12-27 — camera works, not accepted

Variant `camera`, app SHA256 `08ba6e15…4d0b`, owner approval for the write and the photos.

| Check | Result | Source |
|---|---|---|
| Three photos | Received, camera off again; red dot seen | Owner, screenshots |
| Picture | Right way up, not mirrored, natural colors, slightly soft | Owner, screenshots |
| Head stroke after the photos | Smile, then hearts | Owner |
| Studio Stop as the red dot appeared | Dot off, no photo | Owner |
| Faults, refused starts | 0 | Serial |
| Internal heap | 118,304 idle after each photo, 36,940 lowest | Serial |
| Lowest free stack | loop 2,332, camera 6,648, media 8,596 | Serial |

Two runs ended without acceptance, neither because of the camera:

1. The robot got an incomplete pairing packet and stopped after its 2 s limit. The script now
   sends it right after a report. That worked in the next run.
2. The PC session restarted between 12:55:32 and 12:55:50, after the Studio Stop. That cleared
   `HOLD_STOP`, so the hold could not count. Nobody read the USB port in exactly that gap.
   The USB driver can then block each write for up to 2 s, longer than the 6 s session lease
   over one report. Likely, not proven: a 20 s gap in trial 3.2a4 did no harm.

Afterwards the robot was returned to H2.13 (`KoKoBackup/h3-trial-2qrvrolp`). Logs:
`KoKo-Temp/H3-trial-32b.log`, `H3-trial-32b2.log`.

## Trial 3.2b2, camera build kept, 2026-12-27 — accepted

Variant `camera`, app SHA256 `5da61fff…c821`, permanent in OTA0 (`ota=VALID`), H2.13 as the
fallback in OTA1. All 16 MiB matched after both writes. The write tool is locked again.

| Check | Result | Source |
|---|---|---|
| Guided script | Pairing, tap, Studio Stop and hold passed on the first try, 1 session | Serial, owner |
| Photo during the trial | Not taken. The owner agreed to keep the build and take it afterwards | Owner |
| Photo after acceptance | Red dot, photo received, camera off | Owner, screenshot |
| Brightness | Darker than the three photos of 3.2b | Owner, screenshot |

The camera code did not change between the builds. The room was framed differently, with
bright tree lights in a dim room. Likely, not proven: the camera throws away only 2 frames
after each start (`provisionalStaleFrames`), too few for auto exposure to settle. The
owner compared both screenshots and confirms the difference. The earlier one shows a window
with daylight, where the starting exposure is enough. Between the two builds no camera file
differs, only `CapabilityPump.hpp` and `StableMain.cpp`. The next build measures it.

Evidence: `KoKoBackup/h3-trial-myoi_kez`, `-znu9h3qq`; `KoKo-Temp/H3-guide-47a1.log`.

## Trial 3.2d, stroke hearts and exposure settling, 2026-12-27 — accepted

Variant `camera`, app SHA256 `b1b0d62f…fb5c`, permanent in OTA0 (`ota=VALID`), H2.13 as the
fallback in OTA1. All 16 MiB matched after the restore, the install and the accept.

| Check | Result | Source |
|---|---|---|
| Guided script | From connected to `DONE` in one minute, no faults, no reconnect | Serial, owner |
| Stroke across the head | Hearts | Owner |
| Resting finger keeps the smile | Not checked on the robot, native tests only | — |
| Photo | Received, still dark. The room light may have changed | Owner |
| Brightness | 52 at the first frame, 63 in the photo, of 255; 12 frames in 1,557 ms | Serial |
| Memory | lowest internal heap 36,280; free stack loop 2,336, camera 6,728, media 8,616 | Serial |

Settling made the photo only about 20 % brighter, so too few frames is at most a small part of
the cause. Room light or the sensor settings are more likely, neither is proven.

Evidence: `KoKoBackup/h3-trial-32x8iayi`, `-qmpepny4`, `-gnteo961`; `KoKo-Temp/H3-guide-47a1.log`.

## Trial 4.7a, first servo reading, 2026-12-27 — no reading, power not confirmed

Variant `camera`, app SHA256 `b2317216…ca47`, owner approval for the write and one power-on.

| Check | Result | Source |
|---|---|---|
| First start | Wasted: the owner was told to hold the screen before the script was ready. No motor power | Serial |
| Second start, photo, tap | `servo result=power`: switching on was not confirmed, so it was switched off and read back off | Serial |
| Head | No movement, no click noticed | Owner |
| Servo task free stack | 2,708 | Serial |

The step that failed was not recorded. The vendor uses the same registers but never reads them
back. Likely, not proven: the chip needs a moment after a write. The next build repeats each step
for about 10 ms, only notes the input register, and reports the failed register and the bytes from
the servos. Not accepted; H2.13 starts after a restart. Log: `KoKo-Temp/H3-guide-47a1.log`.

## Trial 4.7a, second try, 2026-12-27 — both servos read

Variant `camera`, app SHA256 `c26eb9f2…cf8c`, owner approval for the write and one power-on.

| Value | Yaw (ID 1) | Pitch (ID 2) |
|---|---|---|
| Position, raw | 481–482, about 6.6° | 646, about 8.1° |
| Replies in three seconds | 150 of 150 | 150 of 150 |
| First confirmed torque off after power on | 839 ms | 839 ms |
| Voltage, temperature | 5.1 V, 17 °C | 5.1 V, 17 °C |
| Load, current, errors | 0 | 0 |

- The head did not move (owner).
- Cause of the first failure, confirmed: the input register of PY32 pin 0 stays 0 while the pin is
  an output and the servos have power. It says nothing about motor power.
- After a restart the direction bit stays set, so the boot reading is `driven_low`, also off.
- Servo task free stack 2,696. No capability faults. Log: `KoKo-Temp/H3-guide-47a2.log`.

## Trial 4.7b, first try, 2026-12-27 — stopped before the move

Variant `camera`, app SHA256 `d72397d3…2c7a`, owner approval for the write and slow yaw moves.
One tap gave `servo result=voltage`: the first answer after waking up was valid but all zeros, also
the voltage. Torque was never switched on, power went off, no move. In 4.7a the reading started one
step later and saw no zeros. Not accepted. Log: `KoKo-Temp/H3-guide-47b1.log`.

## Trial 4.7b, second try, 2026-12-27 — first head moves passed

Variant `camera`, app SHA256 `6edcfa14…3c0d`, owner approval for the write and slow yaw moves.

| | Move 1, to the middle | Move 2, aside, Stop pressed |
|---|---|---|
| Result | done | stopped |
| Yaw | 6.8° to 1.5° | 1.5° to 3.4°, target 10° |
| Pitch, held | 8.1° | 8.1° |
| Largest lag | 1.8° | 2.3° |
| Yaw load, of 1000 | 105 | 105 |
| Voltage, hottest servo | 5.0–5.1 V, 18 °C | 5.0–5.1 V, 17 °C |

- Awake with a voltage 1,039 ms after power on, including the 200 ms wait. No lost reading, no servo error, no fault.
- A move counts as finished within 2° of the target, so move 1 ended 1.5° before the middle.
- Ended by Stop, review READY. Not accepted. Owner: the motion was in small jerks, not smooth, and Stop ended it at once.
  Log: `KoKo-Temp/H3-guide-47b2.log`.

## Trial 4.7b2, 2026-12-27 — three speeds compared

Variant `camera`, app SHA256 `b586af3b…0847`, owner approval for the write and yaw moves up to 35°/s.

| Move | Yaw | Largest lag, limit | Yaw load, of 1000 |
|---|---|---|---|
| Start, 20°/s | 3.4° to 9.0° | 4.4°, 6° | 180 |
| Speed 1, 10°/s | 9.0° to -8.7° | 2.7°, 5° | 135 |
| Speed 2, 20°/s | -9.0° to 8.7° | 3.5°, 6° | 135 |
| Speed 3, 35°/s | 8.4° to -8.7° | 4.7°, 7.5° | 150 |

- All four finished. No fault, no lost reading, 5.0–5.1 V, 18 °C at most. Pitch stayed at 8.1°.
- The targets were 10°. Each move ended 1.0–1.3° short, also after the extra 0.5 s, so this is
  probably the dead band of the servo.
- Ended by Stop, review READY. Not accepted. Owner: speed 3, with micro jerks at most; maybe faster later.
  Log: `KoKo-Temp/H3-guide-47b3.log`.

## Trial 4.7c, 2026-12-27 — looking around, first up and down moves

Variant `camera`, app SHA256 `dacdf801…fd74`, owner approval for the write and idle looks with
yaw ±15°, pitch 5–25°, up to 35°/s. Allowed by the activation in Studio, no other command.

| Move | Yaw | Pitch | Largest lag |
|---|---|---|---|
| 1 | -9.0° to -0.9° | 8.1° to 14.3° | 4.2° |
| 2 | -0.9° to -5.0° | 14.3° | 3.5° |
| 3 | -5.0° to -0.9° | 14.3° | 3.4° |
| 4 | -0.9° to -13.7° | 14.3° to 7.8° | 4.3° |
| 5 | -14.0° to 10.9° | 7.8° to 22.1° | 4.2° |
| 6 | 10.6° to 9.6° | 22.1° to 19.3° | 1.7° |
| 7 | 9.6° to 1.2° | 19.3° to 15.0° | 3.5° |
| 8 | 0.9° to 1.8° | 15.0° to 14.0° | 1.8° |

- Eight of eight finished in about 2 minutes. No fault, no lost reading, 5.0–5.1 V, 18 °C at most,
  load up to 150 of 1000 on both axes. The head holds its pitch without power between moves.
- A photo was taken with the permission on, then ended by Stop, review READY. Owner: "all great", wants wider
  angles and slower short moves later. Accepted by the owner: permanent in OTA0 (`ota=VALID`), H2.13 in OTA1 is the fallback.
- Not seen on the robot: a touch or a photo that ends a running move. Both are only tested on the PC.
  Log: `KoKo-Temp/H3-guide-47c.log`.

## Trial 4.7d, 2026-12-27 — wider looks at varying speed

Variant `camera`, app SHA256 `6622aafc…91e4`, owner approval for the write and looks with yaw ±35°,
pitch 5–40°, 12–35°/s, also without the PC.

- Nine of nine undisturbed looks finished: yaw -28.1° to 11.5°, pitch 10.0° to 33.4°. No fault, no lost
  reading, lag up to 3.9°, load up to 135 of 1000, at least 5.0 V, 18 °C at most.
- Look 10 ended by a touch of the head during the move, look 12 by Stop in Studio.
- Looks without the PC did not run in the trial: the image waited for a tap that the owner did not make.
- Accepted by the owner: permanent in OTA0 (`ota=VALID`), H2.13 in OTA1 is the fallback. After the restart the owner
  saw the head move by itself without the PC.
- The first photo, asked for around look 11, was refused for lack of memory (`camera_refused=1`), the next one
  worked. Probable cause: the memory of the move was not back yet. The source now waits 0.2 s after a move
  and tries three times. Not built yet.
  Log: `KoKo-Temp/H3-guide-47d.log`.

## Trial 4.7e, 2026-12-27 — longer looks, rest and sleep

Variant `camera`, app SHA256 `6635cd77…0364`, owner approval for the write, looks up to yaw ±55° and pitch 5–50°, and sleep.

- Six looks finished: yaw -37.1° to 50.9°, pitch 6.5° to 36.5°. No fault, lag up to 4.6°, load up to 150 of 1000,
  at least 4.9 V, 19 °C at most.
- With the trial times Companion rested after 2 minutes and slept 30 s later: the head went down to 5.0°. The owner saw the
  sleepy face. A stroke woke it, the head rose to 14.0° and the looks went on.
- Look 9 ended by a touch during the move. A photo was taken, no refusal. It was dark (last brightness 28), see 3.2e.
- Accepted by the owner: permanent in OTA0 (`ota=VALID`), H2.13 in OTA1 is the fallback. It moved without the PC after
  the restart.
- Not seen yet: the normal times of 15 and 30 minutes, and a small miss or a stall handled by the new rule.
  Log: `KoKo-Temp/keep-47e/H3-guide.log`.

## Trial 4.7f, 2026-12-27 — drowsy, sleep and a lift under a hand

Variant `camera`, app SHA256 `e18f1de0…41b9`, owner approval for the write. **Not accepted.**

- Six looks finished: yaw -29.3° to 50.3°, pitch 5.3° to 48.1°. No fault, lag up to 4.0°, load up to 150 of 1000, 19 °C.
- Drowsy after 2 minutes: the head sank to 10.6°, rose to 13.7°, sank to 7.1°. Asleep after 3 minutes at 5.3°.
- A stroke woke Companion and the head lifted under the hand from 5.0° to 10.6°, then went home. Owner: "super".
- A finger during a move stopped it. One photo, review READY.
- `stack_loop` fell to 416 bytes at the start of the image. An expression from the PC while drowsy draws from deeper
  in the stack and could overflow it. This was not seen, but it is the reason not to accept.
- Petting while awake was not part of this trial. Log: `KoKo-Temp/keep-47f/H3-guide.log`.
- With the image before it, `6635cd77`, the looks stopped by themselves after 15 minutes as planned, after 56 moves.

## Trial 4.7g, 2026-12-27 — the corrected image

Variant `camera`, app SHA256 `e0c3248c…03d6`, owner approval for the write.

- 13 moves finished, two ended by a touch. No fault, lag up to 4.1°, load up to 165 of 1000, at least 4.9 V, 19 °C.
- Drowsy after 2 minutes with nods at 8.1° and 14.3°, asleep after 3 minutes at 5.9°.
- The head lifted under the hand twice: from 5.6° to 11.2° when a stroke woke Companion, from 13.7° to 19.6° while awake.
- One photo, no refusal. `stack_loop` at least 2272 bytes, as in `6635cd77`.
- Accepted by the owner: permanent in OTA0 (`ota=VALID`), H2.13 in OTA1 is the fallback.
- Not seen yet: the normal 30 minutes until sleep, and an expression from the PC while Companion is drowsy.
  Log: `KoKo-Temp/keep-47g/H3-guide.log`.

## Studio check with the robot, 2026-12-28

Accepted image `e0c3248c`, nothing written. First use of the new Studio with the real robot.

- After a cold start one USB pairing, then connected. Activation and emotions from the Emotions page: works.
- Summary from Studio: connection, head touch (zone 2, 1 s) and Stop work. Seen by the owner: it looks around and leans into the hand.
- Stop from the Conversation page: confirmed by the robot.
- Conversation: replies in Ukrainian with Speaker_84 on the PC, it calls itself КоКо. The first message failed,
  because the model needed 32 s to load and a reply may take 30 s.
- The face of the robot did not follow the conversation at first: it was not active, and the switch was on another page.
  After activation it smiled during a happy reply. Its mouth does not move with the voice yet (stage 5). A neutral
  reply leaves the calm face. One switch is on both pages now. The owner tried it the same day:
  the blush of a happy reply appears on the robot, the mouth stays still, and the face ends before a long sentence (S.11).
- One reply was in Russian instead of Ukrainian. The owner wants no Russian or Belarusian at all, so the Host
  blocks both now.

## First trial of the big build, 2026-12-28

Trial image `951a6f76`, approved by the owner. Not accepted: the ten minutes ended before the last steps.
Afterwards the robot was stopped by itself, as designed.

- Written over `e0c3248c` after the return to H2.13, all 16 MiB verified both times.
- Seen in the robot's report: 32 own moves without a fault, drowsiness with five moves, sleep, a stroke woke it, two lifts
  under the hand, a touch ended a move, the face color changed, one talking phase. `stack_loop` at least 3952 bytes.
- **No photo: refused by the robot every time for lack of memory.** The new drawing buffers took 9 KB of the internal memory
  (104 KB free at rest, before 113 KB). The camera check asked for one block of 32,768 bytes and the largest was
  31,732. Even the build before passed with little to spare. Studio called this "finishing the previous action".
- Not tried: named moves, "yes" and "no", brightness of photos.
- Thirteen steps in ten minutes were too many. A trial now has five; everything else is looked at afterwards without a limit.
  Log: `KoKo-Temp/keep-951a/H3-guide-951a-1.log`.

## Big build accepted, 2026-12-28

Image `05c02dc9`, approved by the owner for the write and to stay after a good trial.

- Five steps in 75 seconds after the start: activation, tap, photo, Stop, hold. `review=READY`.
- The photo works: no refusal, 113 KB of internal memory free at rest, 37.9 KB at the lowest during the photo, as before.
- `luma_last` 81, before 28 to 30. The room and the light were not compared, so this alone does not prove brighter photos.
- `stack_loop` at least 3932 bytes, before 2272.
- Permanent in OTA0 (`ota=VALID`), all 16 MiB verified. H2.13 in OTA1 is the fallback.
- The head did not move in this short trial. The same motion code made 32 moves in the trial before.
- Still to be seen, without a time limit: named moves and their sides, "yes" and "no" in a conversation, mouth and voice,
  soft style, a photo in the dark. Log and image: `KoKo-Temp/keep-05c0`.

### Forty quiet minutes, 2026-12-28

`05c02dc9` alone on the USB cable, without the PC connection. Only its report was read, nobody watched the face.

- Drowsy 15 minutes and asleep 30 minutes after the last touch: 20:00:22 and 20:15:21. First time with the normal times.
- 47 moves awake, 45 while drowsy, then the head went down and stayed still.
- No restart, no motor fault, no camera or head sensor fault. Largest miss 4.7°.
- Internal memory stable at 217 KB free without the PC, `stack_loop` 4232 bytes. Log: `KoKo-Temp/keep-05c0/H3-quiet-watch.log`.

### Named moves, 2026-12-28

- "Check movement" in Studio: left, right, yes, no and center, all completed (`named=3e`), no fault, about 20 seconds.
- Seen by the owner: the sides are right (`ownLeft = 1` stays), yes and no look right.
- 600 own moves in 2.5 hours before that, without a fault. Log: `KoKo-Temp/keep-05c0/H3-moves-check.log`.

### Mouth with the voice, 2026-12-28

- The robot reported one talking phase (`talks=1`) for a reply of the PC. Seen by the owner: the mouth moves, accepted.
  Log: `KoKo-Temp/keep-05c0/H3-talk-check.log`.

### Photos in a dim room, 2026-12-28

- Four photos, none refused. Brightness rose from 19-26 in the first frame to 45, 77, 74 and 58 in the last; the builds before
  ended at 26 to 30 in a dim room. The camera needed 1.7 to 3.7 s. The light was not measured.
- Seen by the owner: brighter, accepted. Log: `KoKo-Temp/keep-05c0/H3-photo-check.log`.

### Style, color and gestures with a reply, 2026-12-28

- Soft style and another color on the display: seen by the owner, accepted.
- A reply with a plain yes and one with a plain no: the report shows one move with each of the two talking phases. The owner says
  it works. Log: `KoKo-Temp/keep-05c0/H3-gesture-check.log`.

## Joystick build, 2026-12-29

Image `25459294`, approved by the owner for the write. Accepted after a good trial, OTA0 VALID; H2.13 stays in OTA1.

- Written over `05c02dc9` after the return to H2.13; all 16 MiB verified after each of the three writes.
- Trial by the owner, done 3 minutes after the start: paired, connected, one photo (10 frames, brightness 24 to 36,
  3.6 s), Stop, hold. One own move, no fault, nothing refused for memory.
- Internal memory 112 KB free while connected, at least 31.8 KB during the photo. `stack_loop` at least 3952 bytes.
- Log: `KoKo-Temp/keep-2545/H3-guide.log`.

### Look at the new parts, 2026-12-29

- Joystick: 7 pulls, direction and speed right. Yes, no, their faces and the bubble: good. Sad: the head goes down and comes back.
- Petting: 17 answers (push 1, nuzzle 2, purr 5, melt 4, joy 3, annoyed 2). The purr was hardly felt; the first 15 in
  7 minutes brought no annoyed move, because one petting is forgotten every 45 s.
- 80 moves, no fault, largest miss 6.6°. `stack_loop` at least 3596 bytes. Mood stayed 53. Log: `KoKo-Temp/keep-2545/H3-look.log`.

## Feelings build, 2026-12-30

Image `150eb7bb`, approved by the owner for the write and for keeping it. Accepted after a good trial, OTA0 VALID; H2.13 stays in OTA1.

- Written over `25459294` after the return to H2.13; all 16 MiB verified after each of the three writes.
- The write waited until the head was at rest: a robot that was never paired since its start looks around by itself. A touch of 2 s on
  the display opens the pairing window and stops that.
- Trial by the owner, done 6 minutes after the start: connected, activated, display tap, one photo, Stop, hold. No fault, no guard denial.
- In the check of Studio the head was not touched in time; the look at the new parts follows.

### Look at the petting, 2026-12-30

- 17 answered strokes in 4 minutes: fond, enough, annoyed, offended and forgiven twice. Moves without a fault.
- The owner: already nice, the pace is right. The tremble at the end feels like shaking, not like a vibration; it fits anger.
  Wishes: more hearts first, and one own move for each face. They became the next build. Log: `KoKo-Temp/keep-150e/H3-look.log`.

## A move for each feeling, 2026-12-30

Image `cce34747`, approved by the owner for the write and for keeping it. Accepted after a good trial, OTA0 VALID; H2.13 stays in OTA1.

- Written over `150eb7bb` after the return to H2.13; all 16 MiB verified after each of the three writes.
- Trial by the owner, done 4 minutes after the start: connected, activated, display tap, one photo (15 frames, brightness 20 to 59,
  3.7 s), Stop, hold. No fault, no guard denial, nothing refused for memory.
- Internal memory 112 KB free while connected, at least 37 KB during the photo. `stack_loop` at least 3920 bytes.
- Logs: `KoKo-Temp/keep-cce3/write.log`, `accept.log`.

### Look at the feelings, 2026-12-30

- About 30 answered strokes in 6 minutes: hearts 11, joy 1, shy 2, skeptical 2, angry 10, offended twice and forgiven twice. No fault.
- The owner: the vibration is good (sizes 12 to 17), all fine except that the offence passes too fast and hearts come back at once.
  Both are changed in the source for the next build. A smile and one open eye did not come up. Log: `KoKo-Temp/keep-cce3/H3-look.log`.

## Live camera picture, 2026-12-31

Image `77843399`, approved by the owner for the write and for keeping it. Accepted after a good trial, OTA0 VALID; H2.13 stays in OTA1.

- Written over `cce34747` after the return to H2.13; all 16 MiB verified after each write.
- Trial by the owner, done 4 minutes after the start: connected, activated, display tap, live picture during head moves, Stop, hold.
- Live picture: 95 pictures in 35 s, 2.7 a second, 3.3 to 4.2 KB each, encoder 119 to 149 ms (longest 155), none skipped. No fault, nothing refused for memory.
- Internal memory at least 24 KB free with camera, move and encoder together, largest block 16 KB. Stack never below 3888 (loop), 5832 (camera), 8588 (media) bytes.
- The owner: great; 3 pictures a second is few and there is some delay, good enough for now. The look of the joystick in Studio is not to their liking.
- Logs: `KoKo-Temp/keep-7784/write.log`, `accept.log`.
