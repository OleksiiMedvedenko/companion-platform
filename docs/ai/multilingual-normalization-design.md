# Multilingual input normalization design

Status: implemented development slice for AC-022/023; quality gate remains open.

## Data flow

Studio and `DialogRequestValidator` retain the submitted text, including
spacing. `DialogService` chooses the response locale from that text before
calling the provider. The existing offline `LocalContextResolver` worker
generates lexical suggestions in the selected UK/PL/EN dictionary, scores
them with XLM-R, and returns at most two selected edits. Longer rare typos
can search a bounded 50,000-word frequency index by three-character prefix;
the candidate still needs dictionary validation and contextual scoring. When
a high-confidence first edit is selected, the worker can rescore a remaining
long typo once against the partially repaired phrase.

`IInputNormalizer` returns a typed `ContextResolution` containing the original,
an optional selected reading, optional alternative readings, and the edits
that produced them. Selected readings are **uncalibrated**: the model score is
not a probability. The Host independently reapplies every proposed edit to
the original, bounds count and length, checks unique word boundaries, and
rejects protected or implausible changes. It never replaces `request.Text`.

For a selected reading, Ollama receives JSON user data with
`correctedReading`, `originalUserText` and `suggestionStatus`. For ambiguous
Ukrainian readings it can receive the original plus bounded `possibleReadings`
when `COMPANION_CONTEXT_AMBIGUOUS=1`. This experimental option is **off by
default**: a live comparison showed extra clarification for a clear build
question. Selected UK/PL/EN edits and unchanged input still work. The model
cannot authorize actions, and the existing device gate remains downstream
of dialogue output.

## Safety and fallback

The Host rejects edits involving negation, common emotional contrasts,
Companion/Ollama/COM3, code/path markers, uppercase acronyms, nonletter edits,
overlaps and more than two edits. This list is a conservative boundary, not a
complete semantic parser. Worker failure, timeout, cancellation, absent data
or invalid proposals leave the submitted text unchanged. The existing
`-NoContextualText` launcher option bypasses the stage. No content logging,
cloud calls, new model assets or hardware changes were added.

## Open design work

The worker still uses a message-level locale rather than true token-level
language identification. It preserves mixed-language spans but does not
correct all mixed-language typos. It has no keyboard-layout recovery,
calibrated confidence, personal glossary or general intent classifier. STT
acoustic mistakes, factuality, humor and answer language remain separate
quality problems. These gaps must be evaluated before calling the feature
complete against the owner's full T9 specification.
