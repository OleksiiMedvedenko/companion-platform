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
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-KoKo.ps1 -AiProvider ollama -LocalModel qwen3.5:9b -Firmware H213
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
