# ADR-0006: Contextual spontaneity

Date: 2026-12-14
Status: Accepted

## Context

The companion should feel alive without behaving like a clock-driven reminder system. A cooldown is a minimum separation between reactions, not a promise of activity when it expires. Explicit controls, privacy and safety must remain predictable.

## Decision

Separate eligibility, probability and reaction selection. The domain evaluates the current state, elapsed time and a supplied random sample. The application supplies randomness; tests inject known values. No time-of-day schedule, forced reaction, unlimited retry or LLM call is used for idle behavior.

I-003 adds a manual `simulation.idle_check` probe through the same bounded ingress as sensor events. After a recorded interaction, at least 60 seconds of inactivity, at least 30 seconds between eligible evaluations and at least 15 minutes between spontaneous reactions are required. Muted or stopped state disallows spontaneous reactions. An eligible check has a probability of `0.05 + 0.15 * boredom / 100` of returning the neutral `lookAround` face animation. A failed roll records the check but produces no command; the same event ID cannot roll again. These values are provisional simulator tuning, not product targets.

The automatic idle scheduler, energy, curiosity, presence, meeting/game/music context, reaction variety and anti-repeat selection belong to AC-031/032 and subsequent context adapters. Actual speech and motion require their own output policies. Regular internal evaluation may be used, but the output must not follow a calendar or guaranteed deadline. Later variants should be weighted by current context, personality and recent reactions, including an explicit no-action choice.

## Consequences

For AC-031/032, the owner wants repeated petting to sometimes elicit a
light, context-sensitive sarcastic remark, for example “Я вже майже звик до
цього сервісу.” The response should depend on mood, personality and recent
reactions. Silence remains a valid outcome. Avoid repeated remarks and stop
immediately on mute/stop. Spoken output requires the separate audio gate.
This is a future acceptance scenario; the current touch probe only produces
the existing visual reaction.

The same eligible state may react or stay quiet. Pure policy tests are reproducible without sleeping or probabilistic assertions. The probe does not run autonomously, infer presence, access private information or call hardware. User-initiated touch/login behavior remains stable during foundation verification; further expression variety is planned.
