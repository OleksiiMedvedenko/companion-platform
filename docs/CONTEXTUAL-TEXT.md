# Local contextual text review

## 2026-12-21 update

The provider now keeps the submitted original and passes a selected,
Host-validated reading as separate user data; it no longer silently replaces
the turn. Long rare typos have bounded prefix candidates and can be rescored
after one clear repair. Uncertain alternatives are withheld by default after
a live regression; `COMPANION_CONTEXT_AMBIGUOUS=1` is an experimental UK-only
comparison. See [design](ai/multilingual-normalization-design.md) and
[results](ai/multilingual-t9-results.md). The earlier algorithm and numbers
below describe the previous checkpoint and should not be read as a current
quality gate.

## Scope

The development Host stage proposes bounded spelling repairs before
Ollama receives a turn. Studio retains the original transcript. The stage
works with Ukrainian, Polish and English and uses the selected dialogue locale.
Language selection and speech recognition happen upstream and can still fail.
No hardware, cloud provider, persistent memory or tool execution is involved.

## Algorithm

1. Preserve the original and skip code, paths, URLs and identifiers.
2. Generate a small set of one-edit, split and join candidates using word
   frequencies. Skip capitalized tokens and recognized standalone words.
   Ukrainian candidates can move a misplaced boundary or recover a detached
   verb ending after a subject cue. Two-word edits still require scoring.
3. Filter candidates through the locale's Hunspell dictionary.
4. Score the original and candidates with a local XLM-R masked language model,
   using the sentence and the last 180 characters of up to three supplied turns. Require a score
   improvement and separation from the next candidate.
5. Apply at most two non-overlapping edits. The Host independently checks
   boundaries, uniqueness, character safety and edit distance. On uncertainty,
   startup failure, timeout, cancellation or contention, preserve the original.

The worker warms asynchronously on CPU. One request may use it at a time,
with an eight-second limit inside the dialogue deadline. A failed worker is
restarted on a later request. The worker runs offline and does not log text.
Cancellation still propagates to the caller.

For an isolated definition question, a single alphabetic term of 5–32
letters can trigger a dictionary and frequency lookup. If both lack the
term and the user has not already mentioned it in the supplied history,
the adapter asks for context locally. It does not declare the term fictional.
Rare valid words may need clarification. This path requires a ready worker.
See [local fact notes](LOCAL-FACTS.md) for the separate science reference check.

## Install and run

From the D: repository in PowerShell, with Python 3.12 and internet access
for the initial installation:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Install-CompanionContext.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-CompanionAll.ps1
```

The installer uses sibling KoKo-Temp on D:, pinned package versions and
SHA-256-verified assets. It does not modify system settings. The Ollama launchers enable correction by
default. Use `-NoContextualText` for comparison. The previous `-ContextualText`
switch still works and requires installed files. With no override, missing
assets produce a warning and dialogue continues with the original input.
Wait for `Local context worker is ready.` to test corrections. Fake and
Production paths do not launch the worker.

Build and publish copy the four Python modules, manifest and requirements
under `contextual-text/` next to the executable. Install Python and model
data separately on D:. The launcher supplies `COMPANION_CONTEXT_DATA`. A standalone
development deployment needs the same environment setting.

## Verification

```powershell
$data = 'D:\Olek\my projects\Assistant_Koko\KoKo-Temp'
$python = "$data\context-runtime\Scripts\python.exe"
& $python -I -B .\scripts\contextual-text\test-worker.py $data
```

The integration test also accepts a built Host DLL and an optional loopback
port and content-root directory. It starts its own Host and a stub on 11436,
and requires both ports to be free. Build output and test logs belong on D:.

To reproduce the offline ranking comparison from the repository root

```powershell
$cases = '.\scripts\dialogue-evaluation\cases.json'
$tools = '.\scripts\contextual-text'
& $python -I -B "$tools\lexical_candidates.py" --cases $cases --output "$data\context-hints.json"
& $python -I -B "$tools\context_ranker.py" --cases $cases --hints "$data\context-hints.json" --model "$data\xlm-roberta-experiment" --dictionaries "$data\dialog-dictionaries" --full --output "$data\context-ranked.json"
& $python -I -B "$tools\normalize_ranked.py" --cases $cases --ranked "$data\context-ranked.json" --output "$data\context-normalized.json"
```

Set `COMPANION_EVAL_NORMALIZED` to the last file and use the `normalized` variant
of DialogueEvaluation. The baseline uses the original cases. See
[DIALOGUE-ROBUSTNESS](DIALOGUE-ROBUSTNESS.md) for the build command.
The evaluation mode reads the generated file only for synthetic cases.

Initial regression results were 198 .NET tests, 10 evaluation guard checks,
6 worker smoke cases and the isolated Host integration check. Studio lint,
typecheck, build and 78 tests passed. PowerShell parsing passed for all three
launcher and installer scripts.

The 53-case synthetic comparison changed seven inputs. Examples include
Ukrainian `муні` to `мені`, English `somethng` to `something`, and Polish
`loklnie` to `lokalnie`. The real Host integration test verified the corrected
text reached a loopback Ollama stub. Paired Qwen responses were reviewed
manually, and some remained vague or incorrect. These samples do not establish
an accuracy rate or prove semantic understanding. The full CPU ranking pass
took about 15 seconds for 53 cases after model load on the test machine.

## Limitations and next review

Valid-word substitutions, unknown names, phonetic errors and multiword
rephrasing may remain unresolved. Dictionary coverage is incomplete, and a
high model score can still produce a wrong repair. The current score thresholds
are heuristic and have not been calibrated on owner speech. Review held-out
UK/PL/EN examples, false corrections and latency during ongoing owner review.
Do not treat this stage as authorization for actions or as a replacement for
clarification when the user's intent remains ambiguous.
