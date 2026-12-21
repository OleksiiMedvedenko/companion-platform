# Multilingual normalization results

## Synthetic 120-case evaluation

The offline worker was evaluated on 30 Ukrainian, 30 Polish, 30 English and
30 mixed cases in `scripts/contextual-text/holdout.tsv`. Exact target matches
were 19/30, 19/30, 22/30 and 26/30 respectively, or 86/120 overall. Leaving
all inputs unchanged matched 69/120. The worker missed 32 corrections and
made two incorrect edits. These included changing a Ukrainian verb to a
different meaning and a Polish compilation term to an unrelated word.

No flagged critical case was changed to an incorrect target. This automated
flag is based on exact strings and cannot establish semantic safety. The
worker-only evaluation applies proposed edits without the Host validation layer.
Per-request p95 was 0.563 s UK, 0.500 s PL, 0.438 s EN and 0.313 s mixed on
the local machine, excluding startup. Results depend on hardware.

The corpus was inspected during development and informed a guard for questions
about unknown terms. It is now a regression set. A fresh, independently authored
set and Host-level evaluation are still needed before closing the quality gate.
Run `python -I -B scripts/contextual-text/evaluate-holdout.py <D: KoKo-Temp>`
with the installed context runtime. The synthetic report stays on D:.

Status: provisional evidence, 2026-12-21. Quality gate open.

## Commands and outcomes

- `dotnet test tests/Companion.Tests/Companion.Tests.csproj -c Release --no-restore --verbosity quiet`: 241 passed.
- `python -I -B scripts/contextual-text/test-worker.py <D: KoKo-Temp>`: 16 synthetic cases passed. The canonical Ukrainian phrase produced both selected edits, `розкаєени` to `розкажи` and `муні` to `мені`.
- `python -I -B scripts/contextual-text/evaluate-corpus.py <D: KoKo-Temp>`: 53 synthetic cases in 31.24 seconds including model startup; 7 selected edits and 4 uncertain cases. This is throughput, not per-turn p95.
- `test-host-integration.py` against Release Host and a loopback Ollama stub: passed after rebuilding the Host so the copied worker matched source.
- Studio: 82 Node tests, ESLint, TypeScript check and Vite build passed.

## Real local Host sample

`evaluate-host.py` used the existing Qwen 3.5 9B on D:, local Host and twelve
synthetic questions. Final comparison reports are
`KoKo-Temp/multilingual-normalization-host-review-baseline-v5.jsonl`
(correction off) and `...-v6.jsonl` (final correction on). All 24 calls
completed. Earlier v1–v5 probes guided the changes and are not an
independent holdout. The
canonical `розкаєени муні щось цікаве` reached the model as
`розкажи мені щось цікаве`; the final reply attempted a fact rather than
defining `муні`. In the earlier eight-case paired probe that call took 4.8 s
with correction versus 1.5 s without. In the final twelve-case run it took
2.88 s with correction. These random samples and startup conditions do not
establish p95 or a precise speed delta. The shorter
`що цікавого муні розкажеш` received a direct answer with correction; the
uncorrected comparison invented a character called Muni. An isolated unknown
word received a short local clarification. UK/PL negations were not inverted
in this small sample.

Important failures remain: Qwen invented a claim about whales changing skin
color in one corrected sample, gave an overly broad statement about
astronauts using only radio in another, and offered an invented expansion of
a different code instead of admitting it did not know `QZPM`. The final
Ukrainian open-fact answer also contained a dubious numerical claim. Polish
output included awkward or questionable facts. Input repair cannot validate
generated factual claims. The first implementation treated `муні` as a name
and over-clarified Polish. An experimental ambiguous-reading path later
over-clarified a Ukrainian build question; that path is now disabled by
default. Before filtering, the corpus proposed an unsafe alternative for
`логу` in an uppercase-code question; the Host now rejects edits in that
context. No owner speech benchmark or independent holdout has passed.
