# KoKo — start here

## Current decision

The owner requested a hardware foundation plan before further brain refinement.
The [detailed plan](HARDWARE-FOUNDATION-PLAN.md) is proposed for approval. Confirm
the owner's decision before changing the active sequence. Approval of the plan
does not authorize flashing, motor power or media capture.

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

- H2.13 is the accepted physical display baseline. Owner reports everyday
  reconnect and A2 dialogue checks passed. Long soak remains open.
- H3 pin checks, target compilation, partial link and native mocks passed.
  Camera, shared-bus behavior, head touch and motion remain physically unverified.
  Full link is blocked by Windows Arduino path handling.
- PC push-to-talk and local voices exist. Speaker_84 was approved for Ukrainian;
  Kusal and MC Speech were provisionally accepted for English and Polish.
  Physical microphone, speaker and lip sync remain unverified.
- Local dialogue quality is uneven. The contextual text development set
  scored 86/120 exact matches with two incorrect edits; independent evaluation
  and factuality remain open.

## Next task

If the owner approves the plan, begin with the inert H3/H4 baseline, pinned
toolchain and safety review. Resolve the full-link blocker using explicit D:
paths, audit initialization and verify shared-bus ownership. Keep motors and
capture disabled. Report commands, results and remaining blockers in STATUS.
Request separate approval for an exact flash artifact and each physical trial.
If the owner chooses brain-first, use the evaluation harness and held-out cases
described in the brain priorities document.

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
