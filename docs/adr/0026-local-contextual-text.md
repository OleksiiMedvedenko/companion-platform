# ADR-0026 — Default local contextual text processing

Status: Accepted for local Ollama development, 2026-12-20.

Amendment 2026-12-21: the development provider no longer silently replaces
the submitted text. It passes a Host-validated, uncalibrated selected reading
or bounded Ukrainian alternatives alongside the original. Long rare typos
have a bounded prefix search and one optional rescore after a clear edit.
All ambiguous alternatives are withheld by default pending independent
evaluation; `COMPANION_CONTEXT_AMBIGUOUS=1` enables UK-only local comparison.
The existing opt-out remains; no device authorization changed. See
`../ai/multilingual-t9-results.md` for measured limitations.

## Decision

Add a bounded local spelling candidate pipeline using frequency, dictionary
validation and contextual model scores. Keep the original transcript in the
client and use independent Host validation. Enable it by default in the Ollama launchers with local data on D:. Fail open to the original
text for dialogue when the worker is unavailable. Cancellation remains binding.

The earlier LLM rewrite and intent-planning experiments produced inconsistent
results. Keep them out of the live provider. The new stage makes small
proposals and can abstain. It is not a general intent parser and does not
authorize device or tool actions.

## Consequences

The stage adds a local Python runtime and roughly 1.1 GB of model weights,
plus dependencies and dictionaries. CPU work can add latency. The worker
process is isolated from the Host and has bounded admission and lifetime.
The owner requested default enablement and inclusion in builds.
Allow an explicit opt-out. Ship worker sources and the asset manifest with
the Host. Keep large runtime and language data in separate local installation.
Continue measuring false corrections and latency. See [local contextual text](../CONTEXTUAL-TEXT.md)
and [upstream references](../UPSTREAM-REFERENCES.md).
