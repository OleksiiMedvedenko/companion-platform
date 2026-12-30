# Documents

New here or in a new chat: [NEXT-CHAT](NEXT-CHAT.md), then [STATUS](STATUS.md) and the [plan](HARDWARE-FOUNDATION-PLAN.md). Rules for changes: [AGENTS.md](../AGENTS.md).
One topic has one document. `scripts/check-doc-links.py` checks that this list is complete and every link works.

## Now and next

| Document | Topic |
|---|---|
| [STATUS](STATUS.md) | What is true now |
| [HARDWARE-FOUNDATION-PLAN](HARDWARE-FOUNDATION-PLAN.md) | The main plan: stages, tasks, next robot build |
| [ROADMAP](ROADMAP.md) | Scope, milestones, backlog |
| [IDEAS](IDEAS.md) | The one list of the owner's ideas, not scheduled |
| [NEXT-CHAT](NEXT-CHAT.md) | Short handoff for a new chat |

## Use and check

| Document | Topic |
|---|---|
| [WINDOWS-RUNBOOK](WINDOWS-RUNBOOK.md) | Start, stop, pairing, development commands |
| [STUDIO-HUB](STUDIO-HUB.md) | Pages, themes and rules of Companion Studio |
| [H3-TRIAL-RUNBOOK](H3-TRIAL-RUNBOOK.md) | Writing a robot build and its trial |
| [QUALITY-GATE](QUALITY-GATE.md) | Checks before a release |
| [VERIFICATION](VERIFICATION.md) | Results of checks and their source |

## Robot

| Document | Topic |
|---|---|
| [H3-H4-SAFETY-BASELINE](H3-H4-SAFETY-BASELINE.md) | Safety rules for power, motors, camera and sound |
| [H3-MOTION-PLAN](H3-MOTION-PLAN.md) | Head motion: rules, limits, tasks, joystick |
| [H3-PHYSICAL-EVIDENCE](H3-PHYSICAL-EVIDENCE.md) | Every H3 trial on the robot |
| [H3-HARDWARE-REVIEW](H3-HARDWARE-REVIEW.md) | Review of pins, camera, touch and SDK |
| [HARDWARE-SETUP](HARDWARE-SETUP.md) | The unit, its parts and first setup |
| [FEELINGS](FEELINGS.md) | Every feeling: its face, its move, its vibration and what causes it |
| [FACE-DESIGN](FACE-DESIGN.md) | How the face is drawn |
| [Firmware](../firmware/README.md) | Firmware folders and builds |
| [H2-STABLE](H2-STABLE.md), [H213-EFFECTS](H213-EFFECTS.md), [H2-STUDIO](H2-STUDIO.md) | H2 builds; H2.13 is the fallback on the robot |
| [H1-PHYSICAL-EVIDENCE](H1-PHYSICAL-EVIDENCE.md), [H2-PHYSICAL-EVIDENCE](H2-PHYSICAL-EVIDENCE.md) | Earlier trials and recovery |
| [H2-DEVICE-DESIGN](H2-DEVICE-DESIGN.md) | Design of the connection; the messages are in `contracts/device` |

## Conversation and voice

| Document | Topic |
|---|---|
| [AI-ARCHITECTURE](AI-ARCHITECTURE.md), [A1-LOCAL-AI](A1-LOCAL-AI.md) | Design, local models |
| [DIALOGUE-CONTEXT](DIALOGUE-CONTEXT.md) | What the model gets with a message |
| [A2-DIALOGUE-EXPRESSIONS](A2-DIALOGUE-EXPRESSIONS.md) | Emotions of a reply on the robot |
| [CONTEXTUAL-TEXT](CONTEXTUAL-TEXT.md), [DIALOGUE-ROBUSTNESS](DIALOGUE-ROBUSTNESS.md) | Repair of typed and recognized text |
| [LOCAL-DIALOGUE-EVALUATION](LOCAL-DIALOGUE-EVALUATION.md), [ai/](ai/) | Evaluations and priorities for stage 7 |
| [VOICE-EVALUATION](VOICE-EVALUATION.md), [LOCAL-VOICE-AUDITIONS](LOCAL-VOICE-AUDITIONS.md) | Voices: research and choice |

## Reference

| Document | Topic |
|---|---|
| [adr/](adr/) | Architecture decisions |
| [UPSTREAM-REFERENCES](UPSTREAM-REFERENCES.md) | Outside sources and their licenses |
| [http/companion.http](http/companion.http) | Requests for the simulator |
| [history/](history/) | Finished steps and old checkpoints. Never run commands from there |

## Private material

`docs/local/` is the only private folder and is ignored by Git: working notes, raw evidence, archive. Do not force-add local files.
Keep credentials, raw flash backups and toolchains outside the repository.

After each work session update STATUS and the document of the topic. STATUS keeps only the present; a finished checkpoint goes to `history/`.
