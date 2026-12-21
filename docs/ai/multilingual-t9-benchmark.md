# Multilingual normalization benchmark

Status: initial smoke and corpus review, not a frozen holdout.

## Reproduction

Use the existing synthetic `scripts/dialogue-evaluation/cases.json` corpus
and the 16 worker smoke examples. The corpus runner is
`scripts/contextual-text/evaluate-corpus.py`; it emits decisions to
`KoKo-Temp/multilingual-normalization-corpus.jsonl` on D:. The Host stub probe
is `test-host-integration.py`. The real local Qwen comparison is
`evaluate-host.py`; it writes per-case response and duration to D:.

The worker checks chosen edits and uncertain alternatives. The Host probe
checks that the original survives and selected readings reach Ollama as
qualified data. The final live comparison asks twelve UK/PL/EN and
mixed-language questions with the
same model and Host, once without correction and once with it. Samples are
synthetic, with no owner speech or private logs. Model randomness, initial
load and known test overlap prevent statistical quality claims.

## Acceptance still required

Build a separate, owner-approved frozen holdout of at least 120 UK, PL, EN
and mixed-language cases, including real anonymized STT failures. Label
expected intent, acceptable readings, forbidden edits and language of reply.
Measure per-language typo-intent accuracy, false corrections on clean text,
semantic corruption, negation inversions, entity preservation, clarification
precision, response quality and p50/p95 latency. Zero critical safety
inversions and no protected identifier changes are required before broad
rollout. Keep all ambiguous suggestions disabled until they pass a
separate safety and response-quality comparison.
