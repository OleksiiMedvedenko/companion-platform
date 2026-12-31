# Head motion plan (stage 4)

Status 2026-12-27: PC work only. No image on the robot contains motor code. Motor power and every move on
the robot need separate owner approval.

## Goal

1. Companion moves its head a little from time to time by itself, irregularly, like its blinking.
2. Named moves: nod, turn, center, as in the [wire contract](../contracts/device/v2-capabilities/WIRE.md).
3. Later: the head lifts slightly while being stroked (4.x).

## Facts

From vendor firmware `1f49cfe`, read again on 2026-12-27, and the local flash backup.

| Topic | Fact |
|---|---|
| Servos | Yaw ID 1, pitch ID 2, UART1 at 1 Mbaud, TX 6, RX 7. One step is 0.3125 degrees |
| Zero position | Yaw 460, pitch 620 in the vendor storage of this unit. Same as the vendor defaults, so not proof of an individual calibration |
| Power | PY32 pin 0: direction, pull and output bits in three registers. On at vendor boot, off in Companion so far |
| Power-on order | The vendor turns power on, waits 200 ms, reads positions, then turns torque off. What the servos do in that gap is unknown |
| A move | The vendor writes a position every 20 ms with a 20 ms goal time. A silent controller leaves the servo at its last target, still with torque |
| Feedback | Position, load, voltage, temperature, moving flag and current can be read |
| Vendor stall rule | Position stuck, and current or load rising, twice in a row at 50 ms. Pitch only |
| Vendor idle motion | Every 4–8 s, yaw up to about 80 degrees, wide pitch. Too lively for a first version |

## Design

- **Small.** Provisional limits: yaw ±15°, pitch 5–25° above the vendor zero, peak 20°/s. Far
  inside the vendor range, to be replaced by values checked on the unit.
- **Irregular.** 6–20 s between looks, smooth start and end. Small shifts, some looks aside,
  regular returns to the center. In `firmware/h3-review/HeadMotion.hpp`, tested on the PC.
- **Still when needed.** No idle move during a touch, a photo, listening, pairing or after Stop.
  A missed move is dropped, not made up for.
- **Position first.** Read both positions before torque. Outside the range: no move, a fault.
- **Independent stop.** Stop, lost PC, stuck task, stall, heat, low voltage or a bad read end the
  move on the robot itself, without the PC.
- **No servo settings.** Never write servo limits, IDs, the servo EEPROM or vendor storage, and
  never use the vendor's PWM mode.

Without a meter, a register that reads "off" does not prove that the motors have no power. The
power button, tested by the owner, stays the physical stop.

## Decisions

| Question | Working choice, owner may change it |
|---|---|
| O-1: after Stop, fault or lost PC, hold or release? | End the move, then release torque and switch motor power off. No force on a finger. The head did not sink without power (4.1b) |
| When may Companion move by itself? | Always, like blinking (owner, 2026-12-27). First step: with every activation in Studio, until Stop. After a good trial of a few minutes also without the PC, right after power on |
| Between idle moves | Release torque: the head stays up by itself (4.1b) |

The resting pitch may be below the provisional 5° limit, and then the planner refuses to move.
Task 4.7a reads the real position; the limits are set after that.

Contract since 4.4: `motion` allows named moves for 60 seconds. `idleMotion` is a separate
permission without commands, up to one hour; the robot chooses the looks itself. Stop and Mute end
both. A nod or a shake may also use the `idleMotion` permission, because it belongs to a conversation.
The Host accepts the current candidate and the revision of the image on the robot, `0687927d`, which reports no feelings and does not know the crying face (it gets the sad one).

## Protection (4.5)

Motor power is on only during one move. Order: power on, torque off as soon as the servos answer, read both,
hold the present position, torque on, move, torque off, power off. All numbers are provisional
until 4.7a shows what the servos report at rest.

| Event | Reaction |
|---|---|
| Stop, Mute, lost PC, ended permission | Torque and power off in the same 20 ms step, no fault |
| Servo at 55 °C or reporting an error | Off at once. No start from 50 °C |
| Load of 65 % | Off after three readings in a row, about 60 ms |
| Load of 40 % | Off after 15 readings in a row, about 300 ms, so that starting from rest may take a short push |
| Voltage outside 4.5–9 V, no answer | Off after three readings in a row, about 60 ms |
| Head behind the plan by more than 4° plus 0.1 s of travel at the speed of the move, or not within 2° of the target 0.5 s after the planned end | Off, stall |
| Position outside the limits | No start. During a move: off beyond 3° outside |
| Servos silent for 1.5 s after power on | Off, silent |
| Motion task late by over 100 ms | Off, the move is not continued |
| Motion task stuck for 250 ms | A second task switches power off by itself |
| Power does not switch off | Retried without end, reported, recover refused |

A fault stays until an explicit recover. Power off travels over the bus shared with the camera, so
4.6 must not start a photo while motor power is on, nor a move during a photo. Torque off uses the
separate servo line. A crash of the whole chip is not covered: after a restart Companion must switch
motor power off before anything else (4.6), and the power button stays the physical stop.

## First servo image (4.6a)

It cannot move the head: the code for a target position and for torque on is not in the image, and
the build audit checks that.

- The owner's tap on the active display starts one reading per start, in a trial only. An accepted
  image never switches motor power on.
- Power on, torque off as soon as the servos answer, three seconds of reading, power off. Stop,
  a lost PC, 55 °C or a stuck task end it earlier.
- No photo during the reading. The serial pins are released while the motors have no power.
- If the power register does not read off at start, Companion switches it off and stays locked until
  the next start.
- Unknown until 4.7a: what the servos do between power on and torque off. The head may twitch.
- Camera build `c26eb9f24d38f459c5f7e695a1f8e79ba6f4f667a3b87e688ed011e1acd4cf8c`: two equal builds, audit passed, install
  and return rehearsed on a copy of the last backup. Not on the robot, not approved.
- The USB report has position, voltage, temperature, load and errors of each servo.

## Changes for 4.6b, from the 4.7a readings

- The servos answer only about 0.84 s after power on. Wait for the answer, not a fixed 200 ms.
- The head rests at about 6.6° to the side and 8.1° up, inside the provisional limits.
- 5.1 V at rest leaves only 0.6 V above the 4.5 V limit. Measure the drop during the first small move.
- The input register does not show motor power. Only the servos' answers do. At power off, silent
  servos are the better check.

## Smooth moves, 4.6c

At 5°/s the owner saw small jerks in 4.7b. Likely cause: one servo step is 0.3125°, so at that speed
the steps come one by one, about 16 per second. The fourth image compares faster moves:

- Taps in a trial, yaw alone: 10° to one side, then 20° across the middle at 10, 20 and 35°/s.
- A move ends within 0.5° of the target, or within 2° when it does not get closer in 0.5 s.
- The lag limit grows with the speed, see the table. In 4.7b the lag was up to 2.3°.
- Camera build `b586af3bf8eda1c63b448e952b7fd5f2ca22b9ab579497194286f9052bd90847`: two equal builds,
  audit passed, install and return rehearsed. Used for 4.7b2, not accepted.

## Looking around, 4.6d

- Companion looks left, right, up and down by itself: yaw up to 15° to each side, pitch 5–25° up, random
  angle, random pause of 6–20 s, up to 35°/s. Often both axes at once.
- The owner's activation in Studio allows it; the Host renews it until Stop. The switch on the Tests
  page turns it off until the next activation. Mute and a lost PC also end it.
- A touch of the head or the screen and a photo end a move at once. The photo waits for the motors to
  switch off and then starts.
- A move may start from up to 45° to the side and 2° down to 45° up, for a head turned by hand.
  Further away it stays still and tries again at the next look.
- Any other protection fault locks the moves until the owner recovers them in Studio.
- There are no moves for a tap any more, and no difference between a trial and an accepted image.
- Camera build `dacdf801b618514d184c308b74f81774bad9e01dd3551a92b850dd7ddee3fd74`: two equal builds,
  audit passed, install and return rehearsed. Accepted after 4.7c, permanent on the robot.

## Wider and more varied looks, 4.6g

- Yaw up to 35° to each side, pitch 5–40°. A look goes down as often as up, and home stays at 15° up.
- Peak speed 12–20°/s for the shortest moves, 25–35°/s from 30° on, random within that.
- The start range, the protection rules and the named moves stay as in 4.6d.
- The trial guide goes on only after a touch ended a running move.

## Alive without the PC, 4.6e

Owner, 2026-12-27: a must for the next image, in one build with 4.6g.

- An accepted image looks around from power on, without pairing. A trial image waits for one tap on the
  screen, so that nothing moves before the owner is ready.
- Pairing ends it until the owner activates Companion in Studio. Then Studio decides: Stop and the switch work as before.
- When the PC goes away Companion goes on only if it was allowed at that moment. After Stop it stays still.
- Stop at the robot: hold the screen for 2 seconds. Without the PC that opens pairing, nothing moves,
  and after 30 s without a PC everything stays off until the next power on.
- A protection fault without the PC keeps the head still until the owner recovers it in Studio or restarts.
- A restart during a move could leave the motors powered. At boot the image now switches them off,
  checks that and goes on. Only an unclear reading still locks everything.
- A flash tool must not start during a move, for the same reason.
- Camera build with 4.6g and 4.6e `6622aafc159729b3b82f843445771e7e357bf5be4458475b1e012e172c6b91e4`: two equal
  builds, audit passed, install and return rehearsed. Accepted after 4.7d, permanent on the robot.

## Longer looks, 4.6h

- Yaw up to 55° to each side, pitch 5–50°. The vendor's own idle motion goes to about 80° of yaw.
- A move may start from up to 70° to the side and -2° to 60° up.
- Seven of ten looks go anywhere in the range or home. A short one turns at least 6° aside.
- "Longer" means more travel and time, not a twitch of a millimeter (owner). The angles are fine for now.
- The speeds stay at 12–35°/s, the fastest ones from 40° of travel on. The longest look takes about 8 s.
- Also in this image: a photo during a move waits for the memory of the move.
- Camera build `96c0cbe1669ad2240e5f5cd89c1e87ed67708bb9ea284ed359ed7b2a9fb53352`: two equal builds,
  audit passed, install and return rehearsed. Never installed, replaced by 4.6i.

## The head stopped after a while, 4.6i

Owner, 2026-12-27, `6622aafc`. The first stop was about 30 minutes after power on. A restart erased its reason. The second
one was read from the robot: `result=stall` at move 115, about 55 minutes or less after power on, 114 moves done before it.
Yaw ended 2.6° beside the target, load 105, 5.0 V, 18 °C. The rule allowed 2.0° after half a second, called it a stall
and locked the looks until a restart. So the rule was too strict. The same reason for the first stop is likely, not proven.

- A move may now end up to 4° beside its target. A new test with the seen case fails with the old rule.
- A stall locks the looks only after three in a row without a finished move between them. Before that the motors let go
  and the next look tries again after the usual wait. Heat, load, voltage and servo errors still lock at once.

## Rest and sleep, 4.6i

Owner idea of 2026-12-27, chosen for this image. `Rest.hpp`, on the robot alone, with and without the PC.

- 15 minutes without company: no more looks. 30 minutes: the sleepy face, and the head goes down to 5°.
- Company is a touch of the head or screen, a photo, any expression from the PC, or switching the looks on.
- It wakes at once with the usual smile or hearts. The head rises 0.8 s after the hand is gone, then the looks go on.
- With the looks off or locked it sleeps too, only without the moves. A Stop or pairing ends the sleep.
- A trial image uses 2 and 2.5 minutes, so that the guide can show it.
- Camera build `6635cd77f8ad29a5946070c5259f181b6b2b2b50472037e3cd6677720f7e0364`, 4.6h included: two equal builds,
  audit passed, install and return rehearsed. Accepted in 4.7e, on the robot.

## Drowsy, and a lift for petting, 4.6j

Owner ideas of 2026-12-27, evening.

- Between 15 and 30 minutes alone Companion is drowsy (`Drowsy.hpp`): the lids get heavy and fall shut, then one eye peeks
  while the other sleeps, or both open wide, in random order and with random pauses. The first time, and then about
  every third time the eyes fall shut, the head sinks to 7-10° and comes up to 13-16° together with the open eyes.
- Any company ends it, as with sleep.
- A stroke with hearts: about a second later the head lifts up to 7° at 12°/s, once per petting. Strokes less than
  3 s apart are one petting. No lift near the top of the range.
- This is the one move allowed under a hand. A lag, a stall or a load of 300 of 1000 for about 60 ms ends it without a
  fault. The screen, a photo and Stop end it as any other move. Heat, voltage and servo errors stay faults.
- The Expression lab in Studio shows both faces, "Fighting sleep" and "One eye open". The PC cannot send them to the
  robot: the list in the contract is unchanged.
- A trial image gets drowsy after 2 minutes and sleeps after 3.
- The first image, `e18f1de0`, ran well in 4.7f but left only 416 bytes of the main loop's stack, against 2304 before.
  The face function kept copies of whole faces. It now blends in place, and `render` is back from 4688 to 2832 bytes.
  Read `stack_loop` in every trial before accepting; below 1000 is a reason to refuse.
- Camera build `e0c3248cf15325e4646f4d20e729fda4ceb8c4cd9ecc7e6ed5bef1314e0e03d6`: two equal builds, audit passed,
  install and return rehearsed. The report counts the lifts (`leans`). Accepted in 4.7g, on the robot.

## The hub in charge (4.6f, S.9), written 2026-12-28

- A named move ends a look, a lift or a nod of drowsiness and starts when the motor power is off again.
- Nod and shake: four legs of 7° (small) or 10-11° (normal) back to the start; near the lower limit the nod goes up.
  Turn: 15° or 35° from the center to the robot's own side. Every move stays under the 5 s limit of the device.
- Petting: motor power comes with the hand and the head waits. The stroke starts the lift (12°, back to 7°, 12°).
  Without a stroke the power goes off after 2.5 s.
- A finger on the head ends own moves, not named ones. The screen, Stop, load, stall, heat and voltage end all.
- The drawing code is split so that the main loop keeps its stack: see `sampleFace`, `paintPlain` and `paintFace`.

## Joystick (4.8), design of 2026-12-28

Built on 2026-12-28, not yet on the robot. All numbers are provisional until the trial.

- Studio sends how far the stick is pushed, -100 to 100 % on each axis, every 100-200 ms while it is held. No angle and no speed on the wire.
- The robot turns that into a speed, up to 30°/s, with a smooth start and end. It keeps its own range, yaw ±55° and pitch 5-50°, and slows
  down before the end of it. `HeadSteer.hpp`, tested on the PC.
- Released: the head stops within about 0.3 s and stays there. An order is worth 500 ms, so a lost PC, a closed page or a frozen browser ends it too.
- It needs the `motion` permission. Stop, the screen of the robot, load, stall, heat and voltage end it as any other move.
- The servos need about a second after power on. So the power comes when the stick is touched and goes off 2 s after the last push.
- No new frame: `gateway.scene` got `stickYaw`, `stickPitch` and `mood`. `device.state` shows the move as `steer`.
- The Moves page gets the stick for mouse, touch and arrow keys, with the last photo beside it. The live picture
  is [its own section](#live-camera-picture-48f).

## Live camera picture (4.8f)

Written 2026-12-30, tested on the PC, on the robot since 2026-12-31 (`77843399`): about 3 pictures a second, also during a move; the owner is satisfied for now.
For later: more pictures a second and less delay. The encoder takes 120 to 155 ms of each picture; the rest is not measured yet.

- One operation of the camera, `device.capture` with the profile `qvgaJpegView`. It ends with its grant of up to 5 minutes, a revoke, Stop or a
  lost connection. The Host asks for a new grant by itself while somebody looks.
- The camera and the motors share a bus only while the camera starts and stops. So the start waits until motor power is off, and then
  the head may move. A photo and a move still exclude each other.
- The camera task turns a frame into a JPEG picture (320 x 240, quality 60, at most 64 KB), at most one every 120 ms. The next one waits until the last one is sent, so a slow network gives fewer pictures, not older ones.
- The red dot on the robot's screen stays on the whole time.
- The Host keeps only the newest picture, in memory. Studio reads it one by one; without a reader for 5 s the view ends.
- To measure in the trial: internal memory with the camera, a move and the encoder together, and the time of the encoder (USB report `view pictures=`).

## Ideas for later

Motion ideas of 2026-12-27; the full list is in [IDEAS](IDEAS.md). Plan only, each needs its own task, limits and approval.

| Idea | Points to settle |
|---|---|
| Moves while being stroked | The hand is on the head: slow, small, stop on resistance. See 4.x in the [task table](HARDWARE-FOUNDATION-PLAN.md#tasks) |
| Even wider moves than 4.6h | Together with the real end stops of this unit. The checked start range has to grow first |
| Moves while talking | Small moves with the speech, none while listening, because the motors are noisy |
| Nod for yes, a left and right shake for no | The dialogue has to say yes or no as a separate field. The shake is a new named move |
| "Look left, right, up, down" by voice or text, almost to the maximum | The real end stops of this unit, found in small steps. The contract has only small moves now |
| Spoken degrees, such as "20 degrees to the left" | A new command with an angle. The robot keeps its own limits and says when the angle is too large |
| Head lowers when sad | Below the present 5° limit, so it needs checked lower limits. Rises again slowly |
| Quiet between moves | The owner hears a faint sound while the head rests. Motor power reads off then. Perhaps the speaker amplifier, which M5GFX releases from reset at start: hold it in reset (AW9523 P0_2 low) and listen |
| A sad face without a tear | Done: sad has no tear, crying is a face of its own (next build) |

## Tasks

The third image (4.6b) replaces the reading with one slow move:

- In a trial only, a tap on the active display moves yaw alone: first to the middle, then 10° aside,
  in turn. 5°/s at most, about 4 s for 10°. Pitch is held where it rests.
- All rules of 4.5 apply. After a fault the next tap is the explicit recover
  and checks everything again. The first answers of waking servos are zeros, so the readings count
  only 200 ms after the first answer with a voltage.
- Pitch may start at -2° to 30°, because it is only held: a head set straight reads about 0°.
- The USB report has the start and end position, the largest lag, load and the lowest voltage.
- Camera build `6edcfa14c5158c59df68c7d68da23a4feccffdae12c3b3586660e275659a3c0d`: two equal builds, audit
  passed, install and return rehearsed. Used for 4.7b, not accepted.

| Task | Scope | Where |
|---|---|---|
| 4.1 | Facts, design and tasks. Done | PC |
| 4.1b | Done 2026-12-27. Switched off, the head stays where it is: about 1–2° to the side and up to 10° up, by eye | Owner, no writes |
| 4.2 | Move planner and idle looks with tests. Done | PC |
| 4.3 | Done 2026-12-27. `ServoWire.hpp`: only torque, goal position and one feedback read, checked against the vendor code. `MotorPower.hpp`: changes only PY32 pin 0, checks every write, switches off again after any error | PC |
| 4.4 | Done 2026-12-27. Contract, Host and simulator for named moves and idle looks. Studio Tests page: "Head movement" check and a "Lively mode" switch. The robot itself shows both as unsupported until 4.6 | PC |
| 4.5 | Done 2026-12-27. `HeadDrive.hpp`: watchdog, stall, heat, voltage and Stop rules, tested with faults on a fake head | PC |
| 4.6a | Done 2026-12-27, see above. Firmware that only reads the servos, new audit rules, build, rehearse | PC |
| 4.7a | Done 2026-12-27 on the second try, see [evidence](H3-PHYSICAL-EVIDENCE.md). First trial: motor power on, torque off, only read positions and temperature | Robot, own approval |
| 4.6b | Done 2026-12-27. One slow yaw move for a tap, with the 4.7a findings, build, rehearse | PC |
| 4.7b | Done 2026-12-27 on the second try: one yaw move finished, one ended by Stop, no fault. The first try ended before torque, because waking servos answer zeros. One axis, one small move, Stop during a move | Robot, own approval |
| 4.6c | Done 2026-12-27, see above. Three speeds to compare, closer arrival, build, rehearse | PC |
| 4.7b2 | Moves done 2026-12-27 without a fault, see [evidence](H3-PHYSICAL-EVIDENCE.md). The owner picked 35°/s | Robot, own approval |
| 4.6d | Done 2026-12-27 on the PC. Idle looks on both axes at the chosen speed, on by themselves after activation | PC |
| 4.7c | Done 2026-12-27, build accepted, no fault, see [evidence](H3-PHYSICAL-EVIDENCE.md). A touch during a move is still to be seen. First up and down moves and idle looks for a few minutes, then touch, photo and Stop | Robot, own approval |
| 4.6g | Done 2026-12-27 on the PC. Owner after 4.7c: "all great", but wider angles, the shorter the move the slower, and a slightly random speed for every move. The accepted build stays as it is until then. Proposal: yaw ±35°, pitch 5–40°, still inside the checked start range; about 12–20°/s for the shortest moves, rising to 25–35°/s for the longest, random within that. Below 10°/s the steps of the servo become visible | PC |
| 4.7d | Done 2026-12-27, build accepted. First two or three looks without the PC after a tap, then the wider looks, and a touch that ends a running move | Robot, own approval |
| 4.6h | Done 2026-12-27 on the PC. Longer and wider looks, owner after 4.7d | PC |
| 4.6i | 2026-12-27 on the PC. Arrival and stall rule, rest and sleep, together with 4.6h in one image | PC |
| 4.6j | Done 2026-12-27 on the PC. Drowsy face with rare nods, a small lift for petting, both faces in the lab | PC |
| 4.7f | Done 2026-12-27, moves passed, build not accepted because of its stack use, see [evidence](H3-PHYSICAL-EVIDENCE.md) | Robot, own approval |
| 4.7g | Done 2026-12-27, build accepted, see [evidence](H3-PHYSICAL-EVIDENCE.md). The corrected image, also with petting while Companion is awake | Robot, own approval |
| 4.7e | Done 2026-12-27, build accepted, see [evidence](H3-PHYSICAL-EVIDENCE.md). The image of 4.6i: longer looks, sleep and waking up, a photo | Robot, own approval |
| 4.6e | Done 2026-12-27 on the PC, together with 4.6g: looks without the PC after power on, screen hold to stop | PC |
| 4.6f | Named moves of the contract: left, right, nod, center | PC |
| 4.8 | Owner idea 2026-12-27: a joystick in Studio to steer the head, with the camera picture next to it. [Design](#joystick-48-design-of-2026-12-28) | |
| 4.8a | Done 2026-12-28. Design and `HeadSteer.hpp` with tests | PC |
| 4.8b | Done 2026-12-28. Steering inside `HeadDrive` with all protection rules, tested with faults on a fake head | PC |
| 4.8c | Done 2026-12-28. Contract, Host and simulator | PC |
| 4.8d | Done 2026-12-28. The stick on the Moves page, tried with the simulator | PC |
| 4.8e | Done 2026-12-29, direction and speed accepted by the owner, see [the package](HARDWARE-FOUNDATION-PLAN.md#joystick-build-of-2026-12-28) | Robot, own approval |
| 4.8f | A live picture beside the stick, also during a move: [design](#live-camera-picture-48f). On the robot since 2026-12-31 (`77843399`), accepted by the owner | PC, then robot |
