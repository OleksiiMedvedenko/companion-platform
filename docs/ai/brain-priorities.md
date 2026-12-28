# Companion intelligence priorities

## Historical decision

This earlier brain-first sequence is retained for later evaluation. See [hardware foundation plan](../HARDWARE-FOUNDATION-PLAN.md) and [current handoff](../NEXT-CHAT.md) for the proposed priority.

## Decision

Make dialogue quality the primary workstream. Park camera development at the
current H3 checkpoint. Keep the existing H2.13 physical baseline intact. The
owner wants to understand Companion's capabilities and weaknesses before expanding
hardware integration. Cloud providers and subscription economics remain open.

## Priority 1 — Measure the current brain

Use the existing DialogueEvaluation harness with the installed local model.
Run repeatable, synthetic UK/PL/EN conversations covering context, jokes and
explanations, factual questions, spelling errors, technical help and uncertainty.
Include humor off, explicit corrections and follow-ups after topic changes.
Record model digest, settings, latency, failures and blinded human ratings.
Inspect the actual request path and distinguish model mistakes from missing
context or transcription errors. No new downloads are needed for the baseline.

## Priority 2 — Improve conversation

Fix the highest-impact reproducible failures. Compare changes against a held-out
set and retain only measurable gains. Improve session context and references,
natural Ukrainian, factual uncertainty and situational humor. Preserve the
personality settings and keep serious mode free of forced jokes. Track regressions
and latency. Avoid accumulating prompts for individual examples.

## Priority 3 — Memory and knowledge

Design authorized persistent memory under AC-033/034 with guest isolation,
retention, correction and deletion. Evaluate retrieval on a small owned document
set when justified. Keep knowledge retrieval separate from personal memory.
Evaluate fine-tuning only after baseline and data quality are established.

## Priority 4 — Hardware capability checks

Keep H3 camera work parked. Plan separate microphone/speaker checks under H4
and head-motion checks under H3. Verify board interfaces, power, limits, Stop,
recovery and owner approval before any physical activation. Start with isolated
read-only or mocked checks. Combined camera, audio, motion and emotion firmware
is deferred until each capability has evidence. A voice command such as
“look at me” needs an explicit consent and bounded motion policy.

## Priority 5 — Provider and subscription decision

Keep local inference as the baseline. Compare cloud models only with explicit
authorization, synthetic data and a spending cap. Measure quality and cost per
turn before choosing a subscription price or routing policy. No automatic cloud
fallback or private data transfer is enabled.

## Blocked languages

Owner rule, 2026-12-28: Companion never answers in Russian or Belarusian. The Host asks the model again and, after two
failed corrections, gives the neutral fallback reply in the conversation language.
