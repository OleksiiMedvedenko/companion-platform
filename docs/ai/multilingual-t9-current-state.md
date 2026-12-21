# Multilingual input normalization: current state

Status: targeted pre-change audit for AC-022/023. This documents the
development Ollama path before the 2026-12-21 qualified-reading slice;
see `multilingual-normalization-design.md` for the implemented path.

Studio `DialogSession.send` sends the trimmed draft to `/api/chat`; it can send
up to three recent turns when context is enabled. `DialogRequestValidator`
trims again. `DialogService` selects a response locale from the original text
and calls `IAiProvider`. `OllamaAiProvider` invokes `LocalContextResolver`
before creating its Ollama chat messages. The resolver delegates candidate
generation to `lexical_candidates.py`, contextual scoring to
`context_ranker.py`, and edit selection to `normalize_ranked.py` through an
offline Python worker. Ollama currently receives the edited text in place of
the original. The client transcript retains its submitted draft. Output
validation, expression policy and the device gateway run after the provider;
normalization has no device authorization role.

Existing resources: three Hunspell dictionaries, wordfreq, XLM-R, and a
bounded worker on D:. `-NoContextualText` disables the worker. There is no
separate original/suggestion/uncertainty contract for the Ollama request,
no explicit semantic gate for negation or protected identifiers, and no
calibrated confidence. The current generator proposes `муні` to `мені` but
does not propose a repair for `розкаєени` in the canonical input.

Minimal seam: retain the existing worker, add a typed proposal returned by
`LocalContextResolver`, validate its edits against the immutable submitted
text, and pass original plus qualified suggestion as user data to Ollama.
Keep the feature behind the existing worker opt-out, and evaluate against
frozen multilingual examples before broadening candidate generation.
