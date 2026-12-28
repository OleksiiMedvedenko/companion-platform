# Companion Studio as the hub of the robot

Tasks S.1 to S.4 of the [main plan](HARDWARE-FOUNDATION-PLAN.md#documents-and-studio). The owner approved the
layout on 2026-12-27 and it was built the same day. Visible texts say "Companion Studio" or "Companion".

## Pages

The bar at the top is on every page: real robot or simulator, connection, active, muted, the PC, Mute and **STOP**.

| Page | Holds |
|---|---|
| Companion | Face the robot reports itself and its last changes (from the PC with an older build), sleep steps, activate, greet, emotions while talking, what is allowed now, mood |
| Conversation | Transcript, text, push-to-talk, languages, humor, PC voice, talking face |
| Emotions | One list: 7 the robot uses by itself and when, 7 only by a button, 2 planned. Shown only on the PC or also on the robot; voice sample |
| Moves and camera | Joystick (mouse, touch, arrow keys; needs the robot build of 2026-12-28 evening), one photo, lively mode |
| Checks | Every day: connection, touch, Stop. New: what the owner sees with their own eyes. Closed: photo and head moves. Summary |
| Character and look | Ten traits (read only), theme of Studio, face style Soft or Dot matrix, color, motion; a place for the light of the robot |
| Settings | Page language; closed: simulated events, technical data |

## Rules

- STOP stops the robot, a running check, the conversation, the voice of the PC and the output of the Host. After it
  nothing starts until somebody presses Resume.
- The faces of a conversation reach the robot by one switch, on the Companion and Conversation pages. It activates the
  robot first when needed, repeats a refused step at most twice and gives up after 12 seconds. Stop or a lost connection turns it off.
- The bar shows the sound of the PC. The robot reports itself muted whenever it is not active, so that is not shown.
- "Check everything" on the real robot runs only the everyday checks: no camera and no commanded moves.
- "Ready to start?" on the Companion page reads the PC, model, voices, robot, its build and the days left on the pairing.
  It never acts. Unknown is shown as "checking", a warning does not block, and only Start activates the robot and the faces.
- "Trial of a new robot build" on the Checks page shows one step at a time with the time left. Studio starts
  `scripts/trial-monitor.py`, which only reads the USB port and ends with Studio. Writing a build stays outside Studio.
- Nothing starts by itself when a page opens. A check goes on when the page changes; Escape or STOP ends it.
- What the robot does not report is not shown as fact. Its face, sleep and own moves come from its own report.
- A theme changes only the values in `styles/themes.css`. No other file names a color, except the dark display of the robot. A new theme sets every
  value there and gets a name in `features/hub/theme.ts`; the test checks completeness and contrast.
- Style and color change the face in Studio and are kept in the browser. A robot with the scene contract wears them at
  once, also when it is not active, until it restarts; Studio sends them again to every new session.
- While the PC speaks, Studio says so every 1.5 seconds. The robot moves its mouth and stops by itself 4 seconds after the last word from the PC.
- Emotions live in `features/face/emotionCatalog.ts`. A test compares the list with the Host and the firmware.
- `#checks/uk-UA` opens a page in a language; the older `#tests` still works.

# Before the change

Inventory of 2026-12-27, kept as the reason for the layout.

## What is where now

| View | Holds |
|---|---|
| Live | Simulated pet with its own face, touch zone 1-3, login and idle events, Mute, Stop, Resume, face style and color, mood, boredom, event IDs; below it the conversation: languages, humor, context, PC voice, push-to-talk, transcript, character values (read only) |
| Physical Companion | Taps, reactions, memory, last ACK, Activate, Greet, Stop, conversation emotions on or off, 12 emotions |
| Tests | Robot or simulator, STOP, five checks with a photo, lively mode, summary |
| Expression lab | A third face, 14 emotions, touch, face style and color, animation, speech sample |

## Why it confuses

- Two different Stops. The one in Live stops the simulated pet and its output; the ones in Physical Companion and Tests stop the robot.
- Two faces that look like Companion but are not the face of the robot. Style and color change only the PC picture.
- Activation is in Physical Companion, permissions and lively mode in Tests, conversation in Live, the switch for its emotions in Physical Companion.
- Emotions: 2 in a conversation, 12 in Physical Companion, 14 in the lab, with no mark which ones Companion uses.
- Voice settings are in the conversation, a voice sample also in the lab.
- Technical values (IDs, TTL, revision, heap) stand next to everyday controls. Hints still name firmware H2.9 to H2.13.
