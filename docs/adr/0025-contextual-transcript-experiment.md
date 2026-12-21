# ADR-0025 — Contextual transcript correction experiment

Status: Experimental evaluation completed, live adoption deferred, 2026-12-20.

## Context

The local assistant sometimes treats a transcription error as a new subject.
The existing dialogue model also invents definitions for unknown names.
The owner requested a local experiment before changing the live dialogue path.

## Experiment

The evaluation harness asks the same local Ollama model for a corrected text
using the locale and recent conversation. The original remains available.
The proposal must preserve punctuation, whitespace and word count. Changes
to capitalized words, identifiers with digits or underscores, and mixed-case
words are rejected. Text containing code delimiters, paths or URLs is skipped.
Each changed word is limited to two edits, with a bounded total edit distance.
Failures and timeouts fall back to the original text. The dialogue adapter
then answers the accepted text. This runs only in the evaluation tool.

## Evidence and decision

Qwen 3.5 9B produced six accepted proposals across 34 cases. Some were useful
typo repairs, but `штуцером` became `штучером` and `збір ці` became `збірі ці`.
The original noisy follow-up was rejected by the guard. Two correction requests
failed at the service boundary. Median measured correction time was 0.44 seconds
including one service error, with a maximum of 1.11 seconds in that run.
Gemma 3 12B and Aya Expanse 8B also failed to repair the noisy follow-up in
their ten-case samples. One Gemma correction changed a valid word incorrectly.

The guard cannot establish semantic correctness. Do not enable this stage in
the Host. Further work should evaluate context interpretation or a verified
language dictionary with false-correction tests, including names and code.
No new package or model was adopted. Raw microphone audio was not collected.
