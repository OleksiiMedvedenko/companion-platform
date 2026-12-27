# Engineering documentation

One canonical documentation tree. For a new chat start with [NEXT-CHAT](NEXT-CHAT.md), then [STATUS](STATUS.md), then [ROADMAP](ROADMAP.md) and [VERIFICATION](VERIFICATION.md). Read the root [AGENTS.md](../AGENTS.md) before editing code. The repository is authoritative; archived chat answers are evidence, not current instructions.

| Document | Responsibility |
|---|---|
| [STATUS](STATUS.md) | Current checkpoint and next gate |
| [ROADMAP](ROADMAP.md) | Scope, milestones and backlog |
| [HARDWARE-FOUNDATION-PLAN](HARDWARE-FOUNDATION-PLAN.md) | The main plan: stages, task table, documents and Studio |
| [H3-MOTION-PLAN](H3-MOTION-PLAN.md) | Head motion: rules, limits, tasks |
| [H3-PHYSICAL-EVIDENCE](H3-PHYSICAL-EVIDENCE.md) | Every H3 trial on the robot |
| [STUDIO-HUB](STUDIO-HUB.md) | Pages and rules of Companion Studio, and why they changed |
| [IDEAS](IDEAS.md) | The one list of the owner's ideas, not scheduled |
| [VERIFICATION](VERIFICATION.md) | Test results, provenance and open gates |
| [QUALITY-GATE](QUALITY-GATE.md) | Foundation release criteria |
| [WINDOWS-RUNBOOK](WINDOWS-RUNBOOK.md) | Reproducible development commands |
| [H1-PHYSICAL-EVIDENCE](H1-PHYSICAL-EVIDENCE.md) | Physical boot, flash evidence, rollback and outstanding safety checks |
| [HARDWARE-SETUP](HARDWARE-SETUP.md) | Hardware planning and safety context |
| [FACE-DESIGN](FACE-DESIGN.md) | Renderer design and visual debt |
| [AI-ARCHITECTURE](AI-ARCHITECTURE.md), [A1-LOCAL-AI](A1-LOCAL-AI.md) | AI architecture and implemented A1 evidence |
| [H2-PHYSICAL-EVIDENCE](H2-PHYSICAL-EVIDENCE.md) | Actual H28 transport, output/input, Stop/reconnect and exact H1 restoration |
| [H2-STABLE](H2-STABLE.md) | H29 accepted firmware, physical evidence, daily provisioning and operating limits |
| [H2-STUDIO](H2-STUDIO.md) | Physical Companion operator view, opt-in local controls and physical smoke |
| [H2-EXPRESSIONS](H2-EXPRESSIONS.md) | Historical versioned physical expression audition |
| [H213-EFFECTS](H213-EFFECTS.md) | Accepted visual expression firmware, evidence and limits |
| [NEXT-CHAT](NEXT-CHAT.md) | Compact handoff and working instructions |
| [H2-DEVICE-DESIGN](H2-DEVICE-DESIGN.md) | Design decisions and historical proposals; `contracts/device/v1` is the wire specification |
| [history/](history/) | Archived status and trial instructions; not executable runbooks |
| [VOICE-EVALUATION](VOICE-EVALUATION.md), [UPSTREAM-REFERENCES](UPSTREAM-REFERENCES.md) | Research and future evaluation |
| [adr/](adr/) | Historical architecture decisions |
| [http/companion.http](http/companion.http) | Local simulator HTTP examples |
| [Firmware README](../firmware/README.md) | Firmware-specific build and source details |

## Private material

`docs/local/` is the only private documentation area and is ignored by Git. It contains Ukrainian working notes, the original project roadmap, raw evidence and a single historical archive. The English documents in this directory are the canonical engineering reference; local notes do not supersede them. Do not force-add local files. Keep credentials, raw device flash backups and installed toolchains outside the repository. Never run archived deployment scripts without a fresh review.

After each session, update STATUS, VERIFICATION and the relevant topic document. Update ROADMAP only when scope or sequencing changes. Retain raw logs under `docs/local/evidence/`; do not maintain a second active documentation tree or duplicate the current source tree.
