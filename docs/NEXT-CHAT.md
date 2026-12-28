# Companion — start here

## Current decision

The owner approved the [hardware foundation plan](HARDWARE-FOUNDATION-PLAN.md) on
2026-12-22. Work task by task from its task table, using subagents on disjoint
files. The approval does not authorize flashing, motor power or media capture.

## Read in order

1. [Repository instructions](../AGENTS.md)
2. [Status](STATUS.md) and [roadmap](ROADMAP.md)
3. [Hardware foundation plan](HARDWARE-FOUNDATION-PLAN.md)
4. [H3 hardware review](H3-HARDWARE-REVIEW.md) and
   [upstream references](UPSTREAM-REFERENCES.md)
5. Relevant ADRs and tests for the next scoped change

The [previous handoff](NEXT-CHAT-HISTORY.md) retains historical checkpoints.
The [brain priorities](ai/brain-priorities.md) describe the earlier brain-first
sequence and remain useful for the later dialogue work.

## Current evidence

- The robot runs the H3 camera build `e0c3248c`, see [Status](STATUS.md). Display, touch, camera and
  head motion are verified on the unit. H2.13 is the fallback. The long soak remains open.
- PC push-to-talk and local voices exist. Speaker_84 was approved for Ukrainian;
  Kusal and MC Speech were provisionally accepted for English and Polish.
  Physical microphone, speaker and lip sync remain unverified.
- Local dialogue quality is uneven. The contextual text development set
  scored 86/120 exact matches with two incorrect edits; independent evaluation
  and factuality remain open.

## Next task

The owner wants small steps and low token use. The new Studio layout is built,
see [STUDIO-HUB](STUDIO-HUB.md), the PC side is renamed to
Companion, and both work with the real robot (2026-12-28). Start: `scripts/Start-CompanionAll.ps1` in an elevated
PowerShell; after a cold start of the robot `connect-companion.py --revision H3 --port COM3` in a second one.
Without the robot: `scripts/Start-CompanionSimulator.ps1`. Then in the
[main plan](HARDWARE-FOUNDATION-PLAN.md#next-robot-build): the one big robot build that the owner asked for on
2026-12-28 is written and tested on the PC, app SHA256 `05c02dc9…1e76`. The first trial of it, `951a6f76`, had no memory for photos, see the [evidence](H3-PHYSICAL-EVIDENCE.md). It waits for approval of the exact build and a trial from Studio.

Names: the repository says only Companion. A private name lives in the ignored `appsettings.Local.json`.
`koko-gateway.local`, the C++ namespaces, the firewall rule and the local data folders keep the old name for now (N.2).
The pairing certificate is valid until 2027-01-03; renew it before a later trial.

Named moves (4.6f) are no longer paused, they are in this build. After the trial go on with the main plan in order.

Request separate approval for an exact flash artifact and each physical trial; the write tools stay
locked in code. Check `stack_loop` in every trial, see the [motion plan](H3-MOTION-PLAN.md). Work is on the
branch `feat/h3-h4-foundation`. The [brain priorities](ai/brain-priorities.md) resume in stage 7.

## Daily operation and constraints

Use [WINDOWS-RUNBOOK](WINDOWS-RUNBOOK.md) for normal startup. From the repository
root, the combined local launcher is `scripts/Start-CompanionAll.ps1`. Add
`-Connect` only when provisioning is needed. No routine flash or automatic arm.
Check the runbook for options and existing profile requirements.

Keep large builds, models, test data and recovery files on D: in the adjacent
KoKo-Temp/KoKoBackup directories. Preserve existing C: recovery data. Never
commit secrets, raw media or private logs. No cloud dispatch without explicit
approval. Make scoped local commits; push only on owner request. The owner speaks
Ukrainian; technical documentation and identifiers are English.
