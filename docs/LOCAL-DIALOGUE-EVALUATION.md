# Local dialogue evaluation

## 2026-12-19

The Studio now sends up to three recent completed turns to the selected local
provider by default. The operator can disable this in the conversation settings.
History remains in browser memory and is cleared with the session. No persistent
memory or private profile retrieval is enabled.

The single provider prompt names the selected language, discourages repeated
greetings and generic encouragement, and states the lack of live news access.
Humor remains controlled per turn.

Six synthetic Ukrainian cases were run directly against local Ollama using the
same response schema and generation settings as the Host. The cases covered a
greeting, humor on/off, a contextual follow-up, a port mismatch and current news.
These are qualitative samples and do not establish reliable humor or reasoning.

| Model | Observations with the revised prompt |
|---|---|
| Qwen 3.5 9B | Attempted a joke about the broken build; the no-humor answer still joked and confused software with construction. Technical port explanation was correct. |
| Gemma 3 12B | Short replies and a build joke, but the port explanation was incorrect and the follow-up asked for clarification. |
| Aya Expanse 8B | Understood the contextual follow-up and port mismatch; responses remained encouraging and formal, including when humor was enabled. |

All three acknowledged the lack of live news access in the revised-prompt run.
Warm responses took roughly 1–3 seconds in these samples. Cold loading took
up to 25 seconds across the initial tests. These measurements vary with GPU use.
Aya Expanse uses a noncommercial license. Review its terms before distribution.

Two additional runs at temperature 0.3 still produced inconsistent humor and
context. A real Host request to Qwen 3.5 completed successfully but gave an
unrelated answer to a contextual clarification. The quality issue remains open.
No model was selected as the new default.

## Profile and mood

The Ollama prompt now derives tone from the host personality profile and current
simulated mood. Warmth, care, reply detail, curiosity, initiative, humor,
sarcasm, self-irony, playfulness and grumpiness influence the style instructions.
The per-turn humor switch and tutor mode override playful styling. The model
chooses when humor fits. Examples remain available across topics.

The mood is the existing simulator value, currently influenced by touch events.
It has no autonomous decay or persistent history. The profile remains read-only
in Studio and is configured in Host settings. Style instructions cannot guarantee
that a local model follows them.

Verification covered 175 .NET tests, 72 Studio tests, lint, typecheck and build.
The profile and mood increment subsequently passed 177 .NET tests.
The isolated Host-to-Ollama request succeeded without a device gateway. The
complete Windows launcher could not be exercised in the test environment
because access to the existing private gateway configuration was denied.
Its PowerShell syntax was checked.

## Try a local model

The three models were downloaded to the project-adjacent
`KoKo-Temp/ollama-models` on D:. The optional launcher starts a separate
loopback-only Ollama instance on port 11435 with cloud disabled and stops it
with the launcher. It requires the existing Ollama executable. The default
provider configuration remains unchanged when `-LocalModel` is omitted.

```powershell
Set-Location 'D:\Olek\my projects\Assistant_Koko\companion-platform'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-Companion.ps1 -AiProvider ollama -LocalModel qwen3.5:9b -Firmware H213
```

Use `gemma3:12b` or `aya-expanse:8b` to compare. No physical provisioning is
performed without `-Connect`. Use the usual explicit pairing and arm controls
if physical output is desired. Stop the launcher with Ctrl+C before changing
models. Port 11435 must be free.

The synthetic benchmark can be repeated while the local instance is running.

```powershell
$env:PYTHONIOENCODING = 'utf-8'
py -3.12 -B .\scripts\benchmark-dialog.py --url http://127.0.0.1:11435 --model qwen3.5:9b --project-prompt
```

The benchmark uses a fixed synthetic follow-up history. Real conversational
quality, Polish/English quality and physical expression timing still need
interactive review. Model output may vary between runs.

## 2026-12-20 owner review: conversational failure sequence

Source: owner-reported Studio dialogue, manually reviewed. No audio retained.
The opening greeting was acceptable to the owner. Quality degraded over turns.
This is a reported live session; the exact STT input and correction decisions
were not captured, so the responsible stage is unconfirmed.

| Observation | Evidence | Expected behavior |
| --- | --- | --- |
| Invented fact | Claimed Neptune is a planet on Earth | Give a coherent, accurate example or acknowledge uncertainty |
| Unrequested Russian | Ukrainian follow-up about rain received a Russian answer despite uk-UA metadata | Respond in the selected Ukrainian locale; investigate actual output language validation |
| Oversimplified explanation | Claimed wind holds raindrops until they get heavy | Explain growth and falling accurately; reconsider when challenged |
| Lost technical context | A joke about breaking a build led to advice about wood glue | Interpret build in the programming context, including spelling noise |
| Failed repair | After clarification about code, suggested cargo check or npm run build without knowing the stack | Acknowledge the clarification and give applicable steps or ask for the stack |
| Unintelligible joke | Programmer bought a 'йорк' and wrote code for it | Produce an intelligible joke that survives explanation |
| Misread clarification | 'Поясницей жарт' became a joke about the lower back and a monitor | Infer a likely request to explain the previous joke; clarify if uncertain |
| Contradictory explanation | 'що значить Йорка' led to a new story about programmers buying cats | Explain the original wording honestly or admit the joke did not make sense |

The owner requests Russian output be blocked for this Ukrainian/Polish/English
assistant. Record for the next correction session. Evaluate language validation
and a bounded retry, including mixed-language technical terms and explicit
supported-language overrides. No implementation or gate approval is claimed.

Next review the complete conversation with original transcript, any corrected
text, selected locale and actual response language, using synthetic reproductions
where possible. Compare correction on and off, assess follow-up continuity and
measure latency. Preserve useful opening behavior and existing personality.

## Follow-up implementation

The Host now checks Ukrainian prose for common Russian markers and retries once
with an explicit language instruction. Repeated mismatch fails closed. Code
snippets are excluded from the check. This heuristic does not guarantee language
identification. The dialogue prompt also emphasizes explaining the actual prior
joke and accepting user corrections. 227 .NET tests passed. Recheck the reported
conversation with the live model before accepting conversational quality.

## 2026-12-20 local model comparison

Ran Qwen 3.5 9B, Gemma 3 12B and Aya Expanse 8B on the same 12 cases through
the current Ollama adapter, followed by eight repeated cases per model.
All 60 adapter calls completed. The harness supplies conversation history but
does not run Studio, microphone recognition or the contextual worker. This is
a small manual review, not a statistically reliable ranking.

Qwen had the best overall technical clarification in this sample and a useful
unknown-term response, but invented meanings for typos and once reversed the
CI/local distinction. It also missed the original open request in one noisy
case. Gemma produced a clear Oct 31 / Dec 25 joke and explained it, but sometimes
returned incomplete or very short replies. Aya was quick but often generic,
invented definitions and claimed to have checked sources it could not access.
All three sometimes mishandled uncertain words. None is ready for an
unconditional quality claim.

Median first-pass adapter latency across 12 cases, including initial load,
was 1.11 s for Qwen, 2.04 s for Gemma and 1.17 s for Aya. Model loading,
sampling and machine load affect timing. Reports are in D: KoKo-Temp as
review-*.jsonl and review-repeat-*.jsonl.

Keep Qwen as the provisional default. Evaluate held-out multi-turn conversations
with the complete pipeline before changing the default. Prioritize grounded
answers, language consistency, clarification and truthful uncertainty.

## 2026-12-20 full local review

- Release .NET: 227 passed. Studio: 81 tests, lint, typecheck and build passed.
- STT language: 5 passed. Real synthetic STT, silence and invalid input passed.
  Holos worker passed including 600-character audio and invalid input.
  Piper configuration and combined launcher checks passed.
- Browser and Production isolation gate passed with real loopback Host,
  built Studio and configured local Piper voices. The initial browser run
  lacked voice configuration; the rerun passed. Playwright and Chromium are
  installed in D: KoKo-Temp for this review. Node was v26.15.0, outside the
  supported 22/24 range, so this is not release-toolchain evidence.
- Real Host dialogue: 8 sequential turns per configuration, Qwen without
  and with contextual correction, and Gemma with correction. All 24 requests
  completed. Reports are in D: KoKo-Temp/pipeline-review.jsonl.
- Qwen with correction still invented a grammar joke and an explanation;
  without correction it interpreted the noisy open request as a place name.
  Gemma handled the code clarification but sometimes ended mid-sentence.
  Both contextual configurations asked about the unknown term.
- The first HTTP harness encoded Unicode as escapes and hit 413. It was
  corrected to use UTF-8 and the Studio request-size limit before the
  successful rerun. No inference about Studio failures follows from that run.
- Live owner speech, physical hardware and exhaustive factual accuracy remain
  unverified. Keep the current model default pending broader held-out review.

## 2026-12-20 response completion review

The Ollama adapter now retries once when prose of 30 or more characters lacks
terminal punctuation. A repeated mismatch is rejected within the existing
deadline. This is a conservative heuristic and cannot detect all incomplete
or semantically incorrect replies. It can also retry a valid unpunctuated reply.

229 .NET tests passed. Nine selected real adapter cases each passed for Qwen
and Gemma after the change. A separate 72-response experiment compared English
and Ukrainian instructions on eight short conversations per model. Neither
variant reliably resolved invented facts or missed context, so the production
prompt and default model remain unchanged. Reports are on D: in KoKo-Temp.
The evaluation did not establish general conversational quality.

## Local candidate review

Tested Mistral Small 3.2 24B, MamayLM v2 12B Q4, Gemma 4 12B,
Lapa 0.1.2 Q4 and Qwen 3.5 27B and Qwen 3 30B MoE. Each used the same
ten short conversation scenarios. The latter five ran twice. These were direct
local Ollama JSON-schema requests with a prompt resembling Companion, without the
Host correction layer. Reports and timings are in D: KoKo-Temp.

Mistral invented a definition for an unknown word and failed to explain a joke.
Mamay had natural phrasing but fabricated facts and sometimes left jokes
unfinished. Gemma 4 often added irrelevant material and cut replies short.
Lapa invented a botanical definition for the unknown term. Qwen 27B had
approximately 15.2 s median latency and still produced inconsistent facts.
Qwen 30B MoE had 9 JSON parsing failures in 40 requests and invented a
definition for the unknown term. These samples are small and not a formal ranking.

All six candidate models were removed using Ollama from their individual
test stores. The original model store was untouched. No candidate met the
conversation quality bar. Keep Qwen 3.5 9B provisional and prioritize a
held-out evaluation of the existing pipeline before downloading more models.

## Local model cleanup and thinking-mode review

Removed previously evaluated Gemma 3 12B and Aya Expanse 8B from the
KoKo-Temp Ollama store after the owner requested removal of unsuccessful
models. Qwen 3.5 9B remains. Six prior isolated trial stores contain no model
files. Free space increased by approximately 12.3 GiB.

Compared Qwen 3.5 9B on six direct synthetic inputs with thinking disabled and
enabled, num_predict 1024 and identical JSON schema. The non-thinking calls
completed, but invented an unknown-term definition in one case. All six
thinking calls returned done_reason length and empty final content, around
13.8 seconds each. This direct probe did not exercise the Host context worker.
Thinking mode remains disabled. Report: D: KoKo-Temp/think-review.jsonl.
No satisfactory model or conversational quality gate has been established.

## Local model review: Ministral, Qwen 3, Qwen 2.5 and Q8

Ran two direct Ollama conversations per case against Ministral 3 14B,
Qwen 3 14B, Qwen 2.5 14B and Qwen 3.5 9B Q8, plus the existing Q4
baseline. Each used the same eight short synthetic scenarios in UK, PL
and EN, with up to three sequential turns. This was direct model inference
with a simplified prompt and JSON schema, not the full Studio/Host pipeline.

Ministral invented medication for an unknown word and misread a build as
machinery. Qwen 3 14B fabricated the word meaning and failed the build
and false-premise cases. Qwen 2.5 14B invented unknown-word meanings and
misread the build. Qwen 3.5 Q8 asked about the unknown word once but
proposed a fabricated alternative on repetition. Joke quality remained weak.
The existing Q4 baseline invented a drug definition on both attempts.
This sample does not establish a satisfactory model or a broad ranking.

All four newly downloaded candidates were removed from separate stores
using Ollama. The existing Qwen Q4 remains. Detailed reports are in D:
KoKo-Temp/model-trial-*-results.jsonl and ollama-models-results.jsonl.
Earlier, pre-existing Gemma 3 and Aya models were also removed at the
owner's request, recovering approximately 12.3 GiB.

## Bielik and Ukrainian model research

Tested official SpeakLeash Bielik 11B v3.2 Q4 using two runs of eight
synthetic conversation scenarios against local Ollama. This was direct
inference using a simplified JSON prompt, not the Host pipeline. It
answered a Polish compilation question usefully in both samples and
answered English in English. Ukrainian failures included repeated greetings,
invented definitions for a made-up word, an incorrect false-premise answer
and misreading a build as mechanical. The Polish evidence is limited to one
question per run. Removed the test model from its isolated store.

Zoria 31B is a potential Ukrainian-focused candidate. Its authors report
leaderboard results awaiting independent confirmation, using FP8 rather than
the Q4 GGUF. The Q4 download from Hugging Face was stopped after an estimated
download time exceeding two hours; the isolated partial files were removed.
Zoria remains untested. Source: https://huggingface.co/zoria-lm/Zoria-GGUF.

## 2026-12-29 new model, prompt and a short thought

Two new sets, 40 and 28 questions: [first](../scripts/dialogue-evaluation/heldout-cases.json) and
[second](../scripts/dialogue-evaluation/heldout-cases-2.json). Patterns check 29 and 18 of them; humor was read by Claude, not by the owner.
The old row is the request of the old Host sent directly to Ollama, without its language retry. The new row is the real Host adapter.
The contextual worker and Studio were not part of these two rows.

| Version | Set 1 | Set 2 | Median answer |
|---|---|---|---|
| Before: Qwen 3.5 9B, English rules | 24/29 | 11/18 | 1.0 s |
| After: Gemma 4 26B, new prompt, short thought | 29/29 | 17/18 | 1.9 s |

Set 1 was used while tuning. Set 2 was run after that; its first run gave 14/18, then one general rule was added
(a choice "A or B" also gets a thought) and three unclear questions were rewritten. So 17/18 is not a fully independent result. A repeat after the last change of the
prompt gave 29/29 and 17/18 again, with a different miss (an age task); the old version was run once.

The real Host with the contextual worker also answered six turns on loopback, without the robot, Studio or voice: 1.6 to 3.9 s,
and 6.5 to 7.6 s for the first two. Asked for something interesting, it can still give a vague reply.

What caused the old problems:

- The model. It condoled with "Вітаю вас з втратою", called "приймати участь" correct and mixed formal and informal address.
- The prompt. Fifteen English rules, many of them negative. The same Gemma 12B read far more naturally with a character in Ukrainian;
  Qwen did not improve (22/29), so a prompt alone was not enough.
- No room to think. With thinking off, small tasks failed; full thinking took 10 to 20 s. A `thought` field written before `text`
  in the same JSON gave 22 of 22 on the reasoning questions in about 3 s.
- Graphics memory. Ollama filled the card and the 26B model took 4 to 15 s. With 18 layers on the card it takes 1.5 to 2 s.

The known Ollama fault that ignores `format` with `think=false` does not occur here with 0.40.26; checked with both models.

Rejected: Gemma 4 12B (26 to 27 of 29 without full thinking, foreign letters inside words, Russian words); removed. Qwen 3.5 9B stays as the way back.

Still weak: jokes the model invents itself, overused lines about its own processor, small grammar slips, one practical trap question.
Not measured: speed together with the voice and speech recognition, and the opinion of the owner.

## 2026-12-30 no stored answers

The owner saw the stored jokes and word lists as hardcoding. They are gone, with the science notes and the follow-up pattern.
Every answer now starts with a private `thought` in English whose length the model chooses.

| Version | Set 1 | Set 2 | [Set 3](../scripts/dialogue-evaluation/heldout-cases-3.json) | Median |
|---|---|---|---|---|
| 2026-12-29, lists and stored jokes | 29/29 | 17/18 | 10/13 | 1.9 s |
| 2026-12-30, the model decides | 27/29 | 18/18 | 13/16 | 3.1 s |

One run each. Set 3 was new for both, but the old column is the Python copy of the prompt and lacks the three questions about an earlier reply.
Two of its patterns were widened after correct answers failed them.
In a blind reading by Claude of 15 replies per version, an early form of the new prompt got 17 of 30 points for wit and the old one 9.
A joke on request takes 4 to 12 s and is uneven. The hurt judgement agreed with 38 of 39 lines written by another session.

With the [offline Wikipedia](adr/0028-offline-wikipedia.md) the sets gave 27/29, 17/18 and 13/16, median 3.4 s, and the
[fact set](../scripts/dialogue-evaluation/fact-cases.json) 20/21 instead of 15/21. One of these misses is a correct answer that a pattern rejected.
The hurt judgement was then 39 of 39, twice. Weak spots that remain: counting back from a time, and an earlier false claim that is defended.

### The same day, faster

llama.cpp, shorter thoughts and better article search, see [ADR-0029](adr/0029-faster-replies.md). Speech recognition was loaded on the same card.

| Run | Set 1 | Set 2 | Set 3 | Facts | Hurt | Median of sets 1 to 3 |
|---|---|---|---|---|---|---|
| Before | 27/29 | 17/18 | 13/16 | 20/21 | 39/39 | 3.4 s |
| Shorter thoughts | 28/29 | 18/18 | 14/16 | 18/21 | 39/39 | 1.5 to 1.7 s |
| Final, with the new article search | 27/29 | 17/18 | 13/16 | 19/21 | 38/39 | 1.9 s |

One run each, so a difference of one or two is noise. A fact takes about 4 s because the model answers twice, a joke 3 to 6 s.
In the real Host the time from the end of a synthetic phrase to the finished voice was 2.2 to 5 s for most of 12 phrases, and 7 to 9 s for
two that needed the encyclopedia. Still weak: names of people in Ukrainian spelling, the deepest cave, jokes.

### The same day, honesty and language

| Set 1 | Set 2 | Set 3 | [Set 4](../scripts/dialogue-evaluation/heldout-cases-4.json) | Facts | Hurt | Median of sets 1 to 4 |
|---|---|---|---|---|---|---|
| 28/29 | 18/18 | 14/16 | 21/28 and 24/28, before 20/28 twice | 21/21 | 39/39 | 1.6 to 1.9 s |

- Set 4 asks about things that do not exist, "are you sure" after right and wrong answers, phrases that speech recognition broke, and language.
  Most misses are patterns that want a certain word although the reply fits. The model does not understand "ми яктус засох".
- An explicit hint about misheard words did not help and made replies slower, so it was removed.
- Humour, read blind by Claude: small talk 20 of 32 points for the new text, 17 for the old one, which is a small difference. For jokes on request,
  telling known jokes got 8 of 28 and inventing them 17. Jokes stay the weakest part.
- `min_p` 0.15 instead of 0.05: 3 unknown words in 840 instead of 9 in 828.
- The Ukrainian Wikipedia itself writes "Ріпин", so this spelling is not an error of the model.
- With memory on and three invented facts: 27/29, 18/18, 13/16, 23/28, facts 21/21, hurt 39/39. The difference from the run without memory is within the usual spread.
- Memory through the real Host with an invented person: name, cat, job, interview and coffee were saved, small talk and make-believe were not. High blood pressure waited
  for confirmation. After a restart all were recalled, "I am a teacher now" replaced the old job, and an unknown car was not invented. It once missed the dislike of meetings.
- Voice to voice with memory on: 2.4 to 5 s for 12 phrases, card 10.8 of 12 GB.

- Full thinking is worse here: 10 to 43 s, and for jokes it ran out of 1500 tokens without an answer.
- The model does not reliably know some Ukrainian names: it gives a wrong author for "Тіні забутих предків" in most runs.

```powershell
$env:COMPANION_EVAL_GPU_LAYERS = '18'
dotnet "$data\dialog-eval-build\DialogueEvaluation.dll" http://127.0.0.1:11435 gemma4:26b-a4b-it-qat .\scripts\dialogue-evaluation\heldout-cases.json baseline
```
