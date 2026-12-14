# Engineering status

Last update: 2026-12-14 | Release: v0.1 Foundation + languages | Increment: I-004

## Active backlog

| ID | Task | Status | Exit criteria |
|---|---|---|---|
| AC-001 | Repository, toolchain and CI | Implemented | Release build, lockfiles, dependency review and CI evidence. |
| AC-002 | Versioned contracts | Partial | Local event/reaction contracts implemented; handshake, ACK, heartbeat, sequence and device lifecycle remain. |
| AC-003 | Behavior, ingress and arbitration | Partial | Bounded ingress, display policy, stop/mute and manual idle probe implemented; runtime smoke verification and real resource dispatch remain. |
| AC-004 | React simulator | Planned | Live face, touch/login/control inputs, localized state view. |
| AC-005 | Multilingual fake dialog | Implemented (verification pending) | UK/PL/EN routing, explicit/tutor precedence and short-input fallback implemented; build/test/HTTP checks and localized UI remain. |
| AC-006 | Test suite and gate evidence | Partial | Initial API smoke passed; I-003 application projects build; developer confirmed build-fix success; exact test summary and I-003 smoke evidence remain to be recorded. |

## Increment history

| Increment | Result |
|---|---|
| I-001 | Repository, initial contracts, reducer and HTTP simulation slice. |
| I-002 | Repository NuGet configuration; Windows host startup and head-touch smoke confirmed on 2026-12-13. Full xUnit results were not recorded at this increment. |
| I-003 | Bounded queue, control policy, command TTL, manual spontaneous behavior probe and test coverage. Domain, Application and Host built on Windows; test compilation reported 20 xUnit1051 errors. |
| I-003.1 | Pass the test cancellation token at all 20 reported call sites; developer confirmed the correction worked on 2026-12-14; exact test summary and smoke output not supplied. |
| I-003.2 | Link upstream candidates to existing roadmap tasks and record evaluation checkpoints; documentation only. |
| I-004 | Fake provider, language routing, personality settings, chat endpoint, output policy and tests. |

## Current decisions

- Normal events use a bounded FIFO with 64 pending slots and a two-second queue age. Control events bypass normal admission and share the state lock. Stop/resume invalidate earlier generations; mute permits reactive display only. These are local simulation policies, not physical resource guarantees.
- Cooldowns prevent excessive reactions; they never schedule output. The manual idle probe uses an injected random sample and boredom-dependent probability. Full context, autonomous evaluation and expression variety remain AC-031/032. See ADR-0005 and ADR-0006.
- State, replay cache and commands are process-local. No persistence, device pairing, audio, physical motion, real LLM or remote access yet. Development routes remain loopback-only.

- I-004 dialogue uses client-owned locale continuity, one in-flight turn, no private history and no device output. Real providers remain AC-022/023. See ADR-0007.

## Next steps

1. Record the Release build and xUnit result for I-004; retain developer-reported I-003.1 success without inventing test counts.
2. Restart the Development host; run `scripts/smoke-i003.ps1`, then `scripts/smoke-i004.ps1`. Verify Production state, simulation and chat routes return 404.
3. Begin AC-004 (I-005): React simulator, local proxy, face and chat, UK/PL/EN UI, language continuity per client, stop/mute and stale reply suppression. Review REF-005 expression design.
4. Review dependency lockfiles, audit and CI evidence. Close AC-006 and review the v0.1 gate.

No release gate has passed. Hardware work remains pending device delivery; do not flash firmware before the hardware readiness review.
