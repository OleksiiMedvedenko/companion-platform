# First H3 trial: display only (task 3.1)

Ran on 2026-12-27, see the [evidence](H3-PHYSICAL-EVIDENCE.md). The tools are locked in
code. Each run needs the owner's approval of the exact artifact, in the chat or typed.
Claude runs the write commands; the owner watches the robot and runs the pairing.

Artifact: variant `no-camera`, app SHA256 `4e415c3f…742c`. Camera and microphone are not
used. The image has no motor control. It **replaces the factory firmware** in OTA0; H2.13
stays in OTA1.

## Safety

- Clear the area around the head. Do not hold or turn the head at any time.
- Stop = long press on the power button. Unplugging USB does not stop the robot.
- Use the USB-C port in the base.
- H3 and H2.13 do not power the servos. If the head moves, holds or buzzes, power off.
- No meter is available, so nobody can prove that the servo rail is at 0 V.

## 0. Before any write

1. On H2.13 with USB connected: long press on the power button. The screen must go dark
   and stay dark. If USB keeps the robot running, stop here: there is no emergency stop.
2. Power on. Wait for the H2.13 face. Leave USB connected from now on.
3. In an elevated PowerShell (the pairing folder is private) start
   `Start-KoKo.ps1 -AiProvider fake` and wait for `READY`. If the Host rejects its private
   configuration, check the certificate date first: it lasts 7 days.
4. `Prepare-H3-ReadOnly.py --variant no-camera --snapshot --port COM3`. It must report the
   exact H2.13 image. The robot stays in the ROM loader with a dark screen.

## 1. Install

`Run-H3-Trial.py --install --variant no-camera --port COM3`

It reads all flash, shows the ranges, asks for a typed phrase, writes, verifies everything
and starts H3 once. Do not touch the cable or power until it reports fresh telemetry.
Expected: the face appears, `ota=PENDING`, `capabilities=ALLOWED` on the rail line.

An orange square (top left) means that the rail check locked the capabilities. End the
trial and go to section 4.

## 2. Try it (within 10 minutes from start)

1. In a second elevated PowerShell: `connect-koko.py --revision H3 --port COM3`. Hold the LCD for
   2 seconds and release when asked. Wait for the connected state in Studio.
2. Start a session. Show each expression once. Look for wrong shapes, colors or tearing.
3. Tap the LCD twice, 2 seconds apart. The face must react.
4. Press Stop in Studio. The face returns to neutral.
5. Wait until the serial line shows `review=HOLD_STOP`. It needs steps 2–4 in one session:
   display armed, one LCD tap, then Stop. Without it the trial cannot be accepted.
6. Hold the LCD for 2 seconds and release. H3 stops the radio and stays stopped.

Do not reset or power off now: that ends the trial and starts H2.13 with a dark screen.
Record `heap`, `lowest`, `largest` and the `stack_` values from the serial lines.

## 3. Keep H3

Only if everything above was right:
`Run-H3-Trial.py --accept --variant no-camera --port COM3`

It needs the stopped trial with `review=READY`, then writes one 4 KB sector.
Expected: H3 starts again with `ota=VALID`.

## 4. Return to H2.13

`Run-H3-Trial.py --restore --variant no-camera --port COM3`

Expected: the H2.13 face and `ota=VALID`. Add `--factory` to put the factory firmware back
in OTA0 as well. H2.13 still starts.

## If something goes wrong

| What you see | What it means | What to do |
|---|---|---|
| Dark screen after a reset or power loss | H2.13 runs but refuses the changed metadata. Servos are not touched | Section 4 |
| Tool says STOP | Nothing is retried or reset | Leave USB and power on, report the text |
| Head moves, holds or buzzes | Not expected from H3 or H2.13 | Long power press, report |
| H3 face frozen | Trial failed | Long power press, power on, section 4 |

## Head touch (task 3.2a)

**Needs the owner's approval.** No flash write: the installed H3 `no-camera` already has it.
Starting the test writes 14 setup values into the touch sensor itself (vendor values, lost
at power-off). Nothing is written to the motor or power chips.

1. Unplug USB. Power on from the battery. After the face appears, plug USB into the base
   port. Claude reads the `rail boot` line over COM3. It must say `RAIL off` and
   `capabilities=ALLOWED`, otherwise stop.
2. Start the Host and pair as in sections 0 and 2.
3. Studio, tab "Tests", "Check touch". When asked, touch the top of the head lightly for
   about one second and lift the finger. Do not push or turn the head.
4. Repeat for the front, middle and back. Note the zone number for each place: the vendor
   sources disagree on the direction, so this decides the mapping.
   A touch under 0.7 seconds should give a smile, a longer one a blush. This logic runs on
   the PC; the limit is provisional. Use the recorded durations to correct it.
5. Repeat once without touching. After 30 seconds the result must be "no touch".
6. Press Stop in Studio.

If the head moves, holds or buzzes: hand away, long power press. If the sensor fails five
times in a row, the page reports it and the capability turns off; do not restart, report.
Record: zones, durations, false touches, `fault_head`, `lowest`, `stack_loop`.

## Update H3 to the local touch build (task 3.2a4)

Ran on 2026-12-27 and accepted, see the [evidence](H3-PHYSICAL-EVIDENCE.md). Artifact:
`no-camera`, app SHA256 `ea220bd4…9437`. The tool refuses to install over a running H3, so
every update goes through H2.13.

What changes on the robot:

- A smile about 0.1 s after the head touch starts, a blush after 0.7 s, neutral 1.5 s after
  the touch ends. An LCD tap smiles too. Both work without the PC. A stroke across zones is
  one touch.
- A Host expression always wins. After Stop, on the LCD or in Studio, the robot does not
  react to touch. After a Studio Stop it reacts again when the PC connection ends.
- **The head sensor is now also used without a grant**, only for the face on the robot.
  Its 14 setup values are written at every start. Touches go to the PC only under a grant,
  as before. An unsafe servo rail reading at start still turns the sensor off.

Steps:

1. Section 0, step 2: power on, USB connected. Host ready as in step 3.
2. Section 4 (`--restore`): one 4 KB write. Expected: the H2.13 face.
3. Section 1 (`--install`): 5 MB and 4 KB. The earlier H3 app in OTA0 is replaced; it stays
   in the full backup that the tool makes first.
4. Before pairing: touch the head briefly, then for 2 seconds, then stroke front to back.
   Tap the LCD. Expected: smile; smile then blush; one reaction; smile.
5. Section 2, with the same touches while connected and again after a Studio Stop: nothing
   may react after Stop. All of it must fit into the 10 minutes.
6. Section 3 (`--accept`) only if everything was right, else section 4.

Record `head_local` (1 = sensor works, 0 = failed), `lowest` and `stack_loop`.

## Camera trial (task 3.2b)

**Not approved yet.** Artifact: variant `camera`, app SHA256 `08ba6e15…4d0b`. It includes the
local touch reaction. Rehearsed in memory on the saved image of the robot as it is now.
The write needs the owner's approval of this artifact, and so do the photos.

- A red dot with a white ring must be visible during every photo. The software cannot
  detect a dark panel. No dot: Stop at once.
- During camera start and end, the LCD hold does not react for about 0.3–0.4 seconds, or
  longer on a stuck bus. Keep holding, or press Stop in Studio.
- A failed camera start stays locked until a restart, and a restart ends the trial: return
  to H2.13. Do not repeat the test.
- Photos stay in the memory of the PC for at most 60 seconds. Nothing is saved to disk. Point
  the robot at something neutral, not at people or documents.

Give the owner one step at a time. Start the 10 minutes only when the Host is ready.

1. Host `READY`, robot on, USB connected. Then `--restore --variant camera` and
   `--install --variant camera`, sections 4 and 1.
2. Pair (`connect-koko.py`), wait for the connection in Studio.
3. "Tests", "Take a photo". Watch for the red dot. Check the picture: right way up, not
   mirrored, natural colors. Swapped red and blue is a byte order fault on the PC side.
4. Two more photos. Note `lowest`, `largest`, `stack_cam`, `stack_media` after each: the
   16 KB memory reserve is provisional.
5. Touch the head: the local reaction must still work after a photo.
6. Press Stop in Studio during a fourth photo. The red dot must go off and no picture may
   appear.
7. For the accept gate, in one session: arm the display, one short LCD tap, Stop, wait for
   `review=HOLD_STOP`, hold the LCD for 2 seconds.
8. `--accept --variant camera` if everything was right, else `--restore`.
