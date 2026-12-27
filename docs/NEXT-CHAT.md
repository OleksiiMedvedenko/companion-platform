# KoKo — start here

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

- H2.13 is the earlier accepted display baseline, now the fallback. Owner reports everyday
  reconnect and A2 dialogue checks passed. Long soak remains open.
- H3 pin checks, target compilation, partial link and native mocks passed.
  Camera, shared-bus behavior, head touch and motion remain physically unverified.
  The inert full link passes; see the plan findings.
- PC push-to-talk and local voices exist. Speaker_84 was approved for Ukrainian;
  Kusal and MC Speech were provisionally accepted for English and Polish.
  Physical microphone, speaker and lip sync remain unverified.
- Local dialogue quality is uneven. The contextual text development set
  scored 86/120 exact matches with two incorrect edits; independent evaluation
  and factuality remain open.

## Next task

The owner resumed stage 2 on 2026-12-26 and wants small steps and low token use.
2.8–3.2b2 are done. **The robot runs the H3 camera build
from OTA0, VALID; H2.13 is the fallback in OTA1**, see the [evidence](H3-PHYSICAL-EVIDENCE.md).
Touch reaction and camera work. Touch zones: front 3, middle 2, back 1.
Hearts for a stroke are on the robot; dark photos wait as 3.2e. 4.7a passed: a trial build read both servos, it was not kept. 4.7b passed: the head moved to a tap and Stop ended a move. 4.7b2 passed: 35°/s chosen. 4.6d (KoKo looks around in all four directions by itself after activation) passed 4.7c and is permanent on the robot as `dacdf801`. 4.6g and 4.6e (wider angles, varying speed, looks without the PC) are permanent on the robot as `6622aafc`, 4.7d passed. 4.6h (longer and wider moves, photo fix) and 4.6i (arrival and stall rule, rest and sleep) are permanent on the robot in one image, `6635cd77`, 4.7e passed. 4.6j (drowsy face, lift for petting) is built as `e0c3248c`, 4.7g on the robot needs its own approval. The trial image `e18f1de0` before it was not accepted, a restart brings back H2.13. Next: pick from [IDEAS](IDEAS.md) and the [motion plan](H3-MOTION-PLAN.md), each write with its own approval. The write tools stay locked in code. Tasks are in the [task table](HARDWARE-FOUNDATION-PLAN.md#tasks), using the [stage 2 review](H3-STAGE2-REVIEW.md). Work is on the local branch
`feat/h3-h4-foundation`, pushed on 2026-12-27 after task 4.7d.
Request separate approval for an exact flash artifact and each physical trial.
The [brain priorities](ai/brain-priorities.md) resume in stage 7.

## Daily operation and constraints

Use [WINDOWS-RUNBOOK](WINDOWS-RUNBOOK.md) for normal startup. From the repository
root, the combined local launcher is `scripts/Start-KoKoAll.ps1`. Add
`-Connect` only when provisioning is needed. No routine flash or automatic arm.
Check the runbook for options and existing profile requirements.

Keep large builds, models, test data and recovery files on D: in the adjacent
KoKo-Temp/KoKoBackup directories. Preserve existing C: recovery data. Never
commit secrets, raw media or private logs. No cloud dispatch without explicit
approval. Make scoped local commits; push only on owner request. The owner speaks
Ukrainian; technical documentation and identifiers are English.
