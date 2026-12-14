# Engineering status

Last update: 2026-12-14 | Release: v0.1 Foundation + languages | Increment: I-005.3

## Active backlog

| ID | Task | Status | Exit criteria |
|---|---|---|---|
| AC-001 | Repository, toolchain and CI | Implemented | Release build, lockfiles, dependency review and CI evidence. |
| AC-002 | Versioned contracts | Partial | Local event/reaction contracts implemented; handshake, ACK, heartbeat, sequence and device lifecycle remain. |
| AC-003 | Behavior, ingress and arbitration | Partial | Bounded ingress, display policy, stop/mute and manual idle probe implemented; 12 HTTP smoke checks passed; real resource dispatch remains. |
| AC-004 | React simulator | Partial | Twelve-expression lab with blended motion and two skins; localized read-only host state; live event controls, command mapping and dialogue UI remain. |
| AC-005 | Multilingual fake dialog | Implemented (partial verification) | 12 dialogue smoke checks passed; localized Studio shell implemented; exact xUnit summary and dialogue UI remain. |
| AC-006 | Test suite and gate evidence | Partial | Initial API smoke passed; I-003 application projects build; developer confirmed build-fix success; 24 smoke checks passed; exact xUnit summary, Production route isolation and browser checks remain. |

## Increment history

| Increment | Result |
|---|---|
| I-001 | Repository, initial contracts, reducer and HTTP simulation slice. |
| I-002 | Repository NuGet configuration; Windows host startup and head-touch smoke confirmed on 2026-12-13. Full xUnit results were not recorded at this increment. |
| I-003 | Bounded queue, control policy, command TTL, manual spontaneous behavior probe and test coverage. Domain, Application and Host built on Windows; test compilation reported 20 xUnit1051 errors. |
| I-003.1 | Pass the test cancellation token at all 20 reported call sites; developer confirmed the correction worked on 2026-12-14; exact test summary and smoke output not supplied. |
| I-003.2 | Link upstream candidates to existing roadmap tasks and record evaluation checkpoints; documentation only. |
| I-004 | Fake provider, language routing, personality settings, chat endpoint, output policy and tests. Developer supplied passing I-003 and I-004 smoke output (12 checks each). |
| I-005.1 | Developer confirmed npm install, lint, 8/8 tests, Vite build and browser startup on 2026-12-14. Node 26 ran outside the supported engine range; host was offline during preview. |
| I-005.2 | Expressive Face renderer, dot matrix, animated emotion markers, randomized micro-motion, retry backoff. 17/17 pure tests and isolated browser renderer checks passed; full frontend acceptance pending. |

| I-005.3 | Audio-driven speech preview, hollow mouth, glass tear and impact rings, Dot Matrix default and formatting convention. 23/23 logic tests passed; full frontend acceptance pending. |

## Current decisions

- Normal events use a bounded FIFO with 64 pending slots and a two-second queue age. Control events bypass normal admission and share the state lock. Stop/resume invalidate earlier generations; mute permits reactive display only. These are local simulation policies, not physical resource guarantees.
- Cooldowns prevent excessive reactions; they never schedule output. The manual idle probe uses an injected random sample and boredom-dependent probability. Full context, autonomous evaluation and expression variety remain AC-031/032. See ADR-0005 and ADR-0006.
- State, replay cache and commands are process-local. No persistence, device pairing, audio, physical motion, real LLM or remote access yet. Development routes remain loopback-only.

- I-004 dialogue uses client-owned locale continuity, one in-flight turn, no private history and no device output. Real providers remain AC-022/023. See ADR-0007.

- Studio uses a separate expression lab, not a second behavior engine. The read-only host panel polls actual state. Frontend-local emotions beyond neutral/happy are not device contract values; see ADR-0008.

- I-005.2 uses a shared pose model with Canvas 2D soft/round-dot styles; no backend changes or new dependencies. Face refinement precedes layout based on the design review. See ADR-0009.

## Next steps

1. Apply I-005.3; run web lint, 23 tests and production build. Review speech, tear impact, both skins, reduced motion and reconnect behavior. Preserve the developer-generated npm lockfile. Node 24 LTS remains the CI baseline.
2. Record the exact Release build and 104-case xUnit summary; verify Production route isolation. The 24 backend smoke checks passed on 2026-12-14.
3. Record I-005.2 visual acceptance (developer preferred Dot Matrix); I-005.3 audio/visual acceptance and full frontend checks remain open. Review layout/accessibility in I-005.4/6; evaluate dependency support warnings separately.
4. I-005.4: connect event injection, command TTL and generation, stop/mute controls, stale output suppression and live state. Preserve the loopback origin boundary.
5. I-005.5/6: connect chat and per-client language continuity, add component/browser tests, accessibility checks, dependency review and CI evidence.
6. Close AC-006 and review the v0.1 gate before hardware or real providers.

No release gate has passed. Hardware work remains pending device delivery; do not flash firmware before the hardware readiness review.
