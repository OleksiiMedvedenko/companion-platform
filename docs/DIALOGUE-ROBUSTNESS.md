# Local dialogue robustness review

## Scope and evidence

On 2026-12-20, the actual Host Ollama adapter was exercised against the local
`qwen3.5:9b` service on loopback. The 34 synthetic cases cover greetings, noisy
transcripts, spelling, unfamiliar terms, exact identifiers, missing context,
follow-ups, humor on/off, serious topics, distress, factual uncertainty, actions,
three languages and mixed technical vocabulary. Six cases form a live conversation
that passes the generated replies back as session history. No private audio or
conversation history was collected.

Three complete passes compared the existing prompt, a short context instruction,
and a stronger uncertainty instruction. A fourth pass used the stronger instruction
with temperature 0.25. Each pass returned 34 valid adapter replies. The replies
were reviewed manually for meaning and factuality. Structured output validity does
not establish answer quality. These are single samples per case and variant, with
no controlled seed or statistical significance claim.

## Findings

- The baseline sometimes inferred an open request from the noisy greeting, but
  also invented definitions for `Muni` and a synthetic error code. It sometimes
  answered a timeout question with an unrelated chess explanation.
- Context instructions did not reliably resolve the issue. One response interpreted
  a build failure as a sugar-collection problem. Another invented a programming
  definition for `MUN`.
- Lower temperature produced some useful technical answers and recognized the
  noisy follow-up in the live conversation. It still invented a historical story,
  misread `збірці` as price collection and misstated exact identifiers. It also
  produced humor when explicitly disabled in one sample.
- Gemma 3 12B and Aya Expanse 8B were each sampled on the same 14 difficult cases
  with the baseline prompt. Both also invented definitions for unknown terms.
  Some technical replies were useful, and some responses ended prematurely.
  This limited comparison does not justify changing the configured model.
- No prompt variant was reliable enough to promote. The Host prompt and model
  settings remain unchanged. Preserve exact identifiers and the original transcript.
  A future correction experiment should distinguish confident contextual repairs
  from unknown names, and ask for clarification when meaning is genuinely unclear.
  Evaluate false corrections and latency before enabling it in the live path.

## Reproduce

The harness uses the production adapter and only accepts a literal loopback URL and
approved model names. Start the project-local Ollama using the normal launcher.
Use the project-adjacent D: temp directory for build output and results.

```powershell
$data = 'D:\Olek\my projects\Assistant_Koko\KoKo-Temp'
$env:TEMP = "$data\test-tmp"
$env:TMP = $env:TEMP
$env:DOTNET_CLI_HOME = "$data\dotnet-home"
dotnet build .\scripts\dialogue-evaluation\DialogueEvaluation.csproj -c Release "-p:OutDir=$data\dialog-eval-build\"
dotnet "$data\dialog-eval-build\DialogueEvaluation.dll" http://127.0.0.1:11435 qwen3.5:9b .\scripts\dialogue-evaluation\cases.json baseline
```

Variants are `baseline`, `current` (initial context instruction), `candidate`
(uncertainty instruction) and `focused` (candidate with temperature 0.25). An
optional comma-separated case ID list limits a run. Output is JSON Lines on stdout.
The harness stops after three consecutive provider failures. Store any output on
D:. The `Expect` field is a human review criterion, not an automated pass verdict.
The harness does not test microphone accuracy, device behavior or live news access.

## Contextual correction experiment

The `repair` variant adds a local correction request before the normal answer.
It preserves the original and accepts only bounded word edits with unchanged
structure. Run `dotnet "$data\dialog-eval-build\DialogueEvaluation.dll" --self-test`
for the guard checks, or replace `baseline` with `repair` in the command above.

Qwen accepted six of 34 proposals. Three simple spelling examples improved,
but it also changed `штуцером` to `штучером` and produced `збірі ці`.
The original noisy follow-up was rejected. Two correction requests failed at the
service boundary. Median measured correction time was 0.44 seconds in this run.
Gemma and Aya each tried ten cases and also failed to repair the noisy follow-up.
These single samples do not establish an accuracy rate. See ADR-0025 for the
adoption decision. The live Host remains unchanged.