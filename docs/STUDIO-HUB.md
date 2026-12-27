# Studio as the hub of KoKo

Task S.1 of the [main plan](HARDWARE-FOUNDATION-PLAN.md#documents-and-studio). Inventory of 2026-12-27 and a
layout proposal. **Not approved yet; no Studio code before the owner approves it.**

## What is where now

| View | Holds |
|---|---|
| Live | Simulated pet with its own face, touch zone 1-3, login and idle events, Mute, Stop, Resume, face style and color, mood, boredom, event IDs; below it the conversation: languages, humor, context, PC voice, push-to-talk, transcript, character values (read only) |
| Physical KoKo | Taps, reactions, memory, last ACK, Activate, Greet, Stop, conversation emotions on or off, 12 emotions |
| Tests | Robot or simulator, STOP, five checks with a photo, lively mode, summary |
| Expression lab | A third face, 14 emotions, touch, face style and color, animation, speech sample |

## Why it confuses

- Two different Stops. The one in Live stops the simulated pet and its output; the ones in Physical KoKo and Tests stop the robot.
- Two faces that look like KoKo but are not the face of the robot. Style and color change only the PC picture.
- Activation is in Physical KoKo, permissions and lively mode in Tests, conversation in Live, the switch for its emotions in Physical KoKo.
- Emotions: 2 in a conversation, 12 in Physical KoKo, 14 in the lab, with no mark which ones KoKo uses.
- Voice settings are in the conversation, a voice sample also in the lab.
- Technical values (IDs, TTL, revision, heap) stand next to everyday controls. Hints still name firmware H2.9 to H2.13.

## Proposal

One menu and one bar at the top of every page: real robot or simulator, connection, active, face, awake or asleep, Mute, **STOP**.

| Page | Takes over |
|---|---|
| KoKo | Face, sleep, quick actions, permissions, recent events |
| Conversation | Transcript, text, push-to-talk |
| Emotions | One list: used by KoKo and when, only by a button, planned. Shown on the robot or only on the PC |
| Moves and camera | Lively mode, photo; later named moves and the joystick |
| Checks | The five checks, run all, summary |
| Settings | Voice, languages, humor, character, face style and color, page language; closed by default: simulated events, IDs, memory |

To settle before S.3:

- What STOP does in the bar: the proposal is that it stops the robot and all output of the PC at once.
- The face, sleep and history of the robot need a report from the robot, see S.4b. Until then the page says "unknown" and never guesses.
- Whether the simulated pet stays a separate mode, only in Settings.

Drawings: the pages KoKo and Emotions, made from the face shapes in `faceModel.ts`. Sources in `KoKo-Temp/studio-hub/`.
