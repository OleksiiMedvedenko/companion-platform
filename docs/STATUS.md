# Engineering status

Last update: 2026-12-14 | Release: v0.1 Foundation + languages | Increment: I-005.5

## Active backlog

| ID | Task | Status | Exit criteria |
|---|---|---|---|
| AC-001 | Repository, toolchain and CI | Implemented | Release build, lockfiles, dependency review and CI evidence. |
| AC-002 | Versioned contracts | Partial | Local event/reaction contracts implemented; handshake, ACK, heartbeat, sequence and device lifecycle remain. |
| AC-003 | Behavior, ingress and arbitration | Partial | Bounded ingress, display policy, stop/mute and manual idle probe implemented; 12 HTTP smoke checks passed; real resource dispatch remains. |
| AC-004 | React simulator | Partial | Twelve-expression lab with blended motion and two skins; live state, event controls and command mapping implemented; dialogue UI implemented; full browser verification remains. |
| AC-005 | Multilingual fake dialog | Implemented (partial verification) | 12 dialogue smoke checks passed; localized Studio shell implemented; dialogue UI implemented; exact xUnit and browser results remain. |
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

| I-005.3.1 | Developer review identified repetitive mouth motion, artificial soft tears and unsuitable synthetic voice. Added bounded articulation and optical tear refinement; voice shortlist recorded. 27/27 logic tests passed. |

| I-005.4 | Live/Local Lab separation, versioned event client, current-state confirmation, TTL/generation handling, stop preemption and local hold, exact development origins. 38/38 logic tests passed; developer supplied 15/15 proxy smoke checks and reported manual UI acceptance, except positive idle reaction not observed. Release and full npm summaries remain open. AI extension and remaining speech design debt documented. |

| I-005.4.1 | Record passing proxy smoke checks and developer manual review; clarify idle eligibility and capture repeated-touch personality backlog. Documentation only. |

| I-005.5 | Multilingual text UI, bounded session transcript, validated continuity, cancellation, read-only host personality and per-turn options. 49/49 web logic tests passed; full build and browser verification pending. |

## Current decisions

- Normal events use a bounded FIFO with 64 pending slots and a two-second queue age. Control events bypass normal admission and share the state lock. Stop/resume invalidate earlier generations; mute permits reactive display only. These are local simulation policies, not physical resource guarantees.
- Cooldowns prevent excessive reactions; they never schedule output. The manual idle probe uses an injected random sample and boredom-dependent probability. Full context, autonomous evaluation and expression variety remain AC-031/032. See ADR-0005 and ADR-0006.
- State, replay cache and commands are process-local. No persistence, device pairing, audio, physical motion, real LLM or remote access yet. Development routes remain loopback-only.

- I-004 dialogue uses client-owned locale continuity, one in-flight turn, no private history and no device output. Real providers remain AC-022/023. See ADR-0007.

- Studio uses a separate expression lab, not a second behavior engine. Live mode polls actual state and displays only confirmed, correlated, time-limited commands. Frontend-local emotions beyond neutral/happy are not device contract values; see ADR-0008.

- I-005.2 uses a shared pose model with Canvas 2D soft/round-dot styles; no backend changes or new dependencies. Face refinement precedes layout based on the design review. See ADR-0009.

- I-005.4: browser sends existing v1 simulator events; it does not calculate authoritative mood or invent a command. Only responses to its own correlated events can produce transient reactions. Stop/mute remain host-owned; local hold is a presentation safeguard, not a physical stop. See ADR-0011.
- FACE-001: mouth shape/angle still feels fish-like in developer review. Deferred to AC-024 with REF-019/020; no new face-only increment.
- AI-001–008: hardware profile and future Ollama/Claude routing, resources, model lifecycle, benchmark, fallback, Intelligence Center and privacy documented in AI-ARCHITECTURE.md. No AI runtime changes now.

- BEH-001: repeated rapid petting should occasionally trigger a playful, mildly sarcastic boundary reaction, not just silent cooldown suppression. Deferred to AC-031/032 (v0.4); see ROADMAP.md.
- Manual idle checks are diagnostic probes, not autonomous scheduling. Developer observed both Suppressed and Applied without visible reaction. This is compatible with an eligible unsuccessful roll; the receipt alone cannot establish whether a command was emitted. Positive live idle animation remains unobserved.

## Next steps

1. I-005.4 proxy smoke passed (15/15); manual UI scenarios reported passing apart from positive idle reaction not observed. Record full web lint/test/build output when available; preserve the existing lockfile. Review idle diagnostics in I-005.6.
2. Record the exact Release build and expected 115-case xUnit summary (104 previous + 11 origin-policy cases); verify Production route isolation. The 24 backend smoke checks passed on 2026-12-14.
3. Verify I-005.5: full build, web checks, dialogue proxy smoke and browser acceptance. Provider remains Fake; no additional face-only increments.
4. Next implementation after verification: I-005.6: component/browser tests, accessibility checks, dependency review and CI evidence.
5. Close AC-006 and review the v0.1 gate before hardware or real providers. Track remaining aesthetic notes in FACE-DESIGN.md; voice auditions and provider selection in VOICE-EVALUATION.md are AC-020/021/024 (v0.3).

No release gate has passed. Hardware work remains pending device delivery; do not flash firmware before the hardware readiness review.
