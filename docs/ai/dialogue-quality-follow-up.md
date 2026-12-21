# Dialogue quality and provider evaluation

## Owner review — 2026-12-21

The owner found ordinary conversation broadly usable. Ukrainian humor remained
weak. One programming joke referred to flying chickens and Wi-Fi, then the
assistant failed to explain its own joke on two follow-ups. Other replies
contained awkward grammar and an unnatural suggestion to sing the alphabet.
The owner also reported a lack of memory. These are observations from one
session, with no captured provider request or token telemetry.

The Studio currently offers recent session context and defaults it on. The
client sends at most three completed turns, with each side truncated to 400
characters, and may drop older turns to fit the request limit. This provides
short-term context. Persistent, authorized memory remains unimplemented.
The session transcript alone cannot establish whether the option was enabled
or which history reached the provider.

## Planned evaluation

1. Reproduce the joke/explanation sequence using synthetic UK/PL/EN fixtures.
   Compare context enabled and disabled, including follow-ups after intervening
   turns. Check exact request construction and truncation without logging private
   conversations. Measure factuality, grammar, humor comprehension and continuity.
2. Compare the current local model with candidate OpenAI and Anthropic models
   only after explicit approval for external dispatch and a spending limit.
   Use identical synthetic prompts, personality settings and history. Score
   naturalness, factuality, humor on/off, explanations and multilingual consistency.
3. Measure input/output tokens, latency, failures and cost per completed turn.
   Include reasoning tokens where billed, retries and growing context. Record
   model versions and settings. Select a provider only after owner review.
4. Design persistent memory under AC-033/034 with authorization before retrieval,
   guest/shared isolation, explicit retention and deletion controls. Keep cloud
   dispatch filtered and opt-in under AI-002/008. No private memory in benchmarks.

## Illustrative API costs

Standard text rates checked 2026-12-21, USD per million input/output tokens.
Assume 100 turns/day for 30 days, 2,000 input and 250 billed output tokens/turn.
That is 6M input and 0.75M output tokens/month, without caching or extra calls.

| Model | Input / output | Example month |
|---|---:|---:|
| GPT-6 Luna | $0.10 / $0.50 | $0.98 |
| GPT-6.1 Terra | $1 / $5 | $9.75 |
| GPT-6.2 Sol | $2 / $10 | $19.50 |
| Claude Haiku 5.5, prompts up to 100k | $0.10 / $0.50 | $0.98 |
| Claude Sonnet 5.5 | $2 / $10 | $19.50 |

Sources: [OpenAI pricing](https://developers.openai.com/api/docs/pricing),
[Anthropic Haiku pricing](https://www.anthropic.com/claude/haiku) and
[Anthropic Sonnet pricing](https://www.anthropic.com/claude-sonnet-5-5).
Rates and availability can change. Estimates exclude taxes, audio, tools and
additional requests. Longer prompts or reasoning can increase the actual bill.
No paid API call or provider change was made.
