# Engineering status

Only what is true now, 2026-12-29. Older checkpoints: [history](history/STATUS-through-2026-12-27.md).

## Robot

**H3 build `77843399` (feelings, live camera picture) in OTA0, VALID, since 2026-12-31.** H2.13 in OTA1 is the fallback.
Factory firmware is only in the backups. Evidence for each trial: [H3-PHYSICAL-EVIDENCE](H3-PHYSICAL-EVIDENCE.md).

What Companion does, with or without the PC:

- looks around by itself in all four directions, at varying speed; a touch stops a move;
- after 15 minutes without company it fights sleep, after 30 it sleeps; a stroke wakes it;
- smiles at a touch, shows hearts for a stroke and lifts its head into the hand.

With the PC: expressions, color and style of the face, a mouth that moves with the voice, yes and no by head, named moves,
single photos also in a dim room, Stop. The robot reports its face, sleep and moves. The owner accepted all of this with the build before, `05c02dc9`.

The pairing lives in the memory of the robot: after a restart it is paired again over USB. New connections work for 8 hours after a pairing.

New since then and accepted: joystick, livelier petting, speech bubble, faces for yes and no, sad with a lowered head.
**Open:** a night asleep, and the wishes for the [next build](HARDWARE-FOUNDATION-PLAN.md#next-robot-build).

## PC

- [Companion Studio](STUDIO-HUB.md) is the control panel: seven pages, four themes, one Stop, trials of a new build.
  The new look of 2026-12-28 passed the simulator tour; the owner has not used it with the robot yet.
- The start of Companion renews the pairing certificate by itself. Tested on temporary folders; the first real renewal is due from 2027-01-01.
- Conversation: local `gemma4:26b-a4b-it-qat` through a private llama.cpp server (Ollama if it is missing, [ADR-0029](adr/0029-faster-replies.md)), no cloud, see the [comparison](LOCAL-DIALOGUE-EVALUATION.md#2026-12-29-new-model-prompt-and-a-short-thought). Not yet heard by the owner. Never answers in Russian or Belarusian. Push-to-talk with local faster-whisper large-v3-turbo on the graphics card.
- Memory of the owner: short facts in one local file, off until the owner turns it on ([ADR-0030](adr/0030-local-memory.md)). Tested with the real model and an invented person, not yet by the owner.
- Voices: HolosTTS Speaker_84 (Ukrainian), MC Speech (Polish), Kusal (English).

## Open

- Robot: long soak of 2 and 8 hours; an expression from the PC while drowsy; microphone and speaker (stage 5).
- Dialogue: better since 2026-12-30, but own jokes and time arithmetic are still uneven; facts come from an [offline Wikipedia](adr/0028-offline-wikipedia.md), about 5 s per answer; speed together with the voice is not measured. The contextual text set gave 86 of 120 exact matches with two wrong edits;
  an independent evaluation is missing. Work resumes in stage 7, see [brain priorities](ai/brain-priorities.md).
- No [release gate](QUALITY-GATE.md) is closed.

## Checks on the PC

On 2026-12-28: 47 native C++, 181 Python, 365 .NET and 147 Studio tests, the browser check and the simulator tour. They do not prove
hardware behavior. Commands: [WINDOWS-RUNBOOK](WINDOWS-RUNBOOK.md) and [QUALITY-GATE](QUALITY-GATE.md).

Next work: the [plan](HARDWARE-FOUNDATION-PLAN.md#documents-and-studio).
