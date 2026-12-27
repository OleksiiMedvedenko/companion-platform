# Multilingual normalization rollout

The existing D: installation and `-NoContextualText` opt-out remain the
rollback path. Ollama launchers start the local worker when assets are
installed; missing assets fall back to original input. The first release
keeps selected UK/PL/EN spelling edits. Uncertain alternatives stay out of
live dialogue by default. Local experimental configuration
`COMPANION_CONTEXT_AMBIGUOUS=1` allows Ukrainian alternatives for comparison.
No model selection, STT or hardware setting changes.

Review the original Studio transcript and generated reply after restart.
Compare a difficult phrase with `-NoContextualText` if interpretation looks
wrong. Treat the current score as uncalibrated and the real-model sample as
exploratory. Enable more language-specific ambiguity handling only after a
frozen holdout shows fewer missed intents without semantic regressions.
