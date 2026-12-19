# A1 — Local text AI spike

Status: A1 owner-side manual and regression verification passed; foundation release and remaining quality evidence open. See ADR-0013. No firmware, LAN listener, speech, model manager, private memory or cloud integration is included.

## Design

The existing Application dialogue service selects the locale and enforces guest privacy, one in-flight turn and output permission. The Host adapter sends only one system message and the current user text to the local Ollama `/api/chat` endpoint. It requests JSON Schema output with `text`, `locale`, `emotion`, disables streaming and thinking, and independently validates the response. Maximum reply: 600 UTF-16 code units; maximum HTTP body: 32 KiB. No tools, retries or automatic downloads. The model cannot issue device commands. The locale label is validated but linguistic quality is not guaranteed by a schema. Existing language detection remains heuristic, not model-based.

Fake is the default (5 s deadline); Ollama is opt-in (30 s default, configurable 1–30 s), Studio uses a 35 s total request/confirmation budget. The adapter cooperates with cancellation; output is rechecked against stop/mute permission after completion. The runtime may continue GPU work after cancellation. Invalid/unavailable output returns the existing localized fallback, labeled with the selected provider. The named HTTP client disables redirects, proxy and cookies; its endpoint must be IPv4 loopback. Only qwen3:8b and qwen3:4b are allowed for this spike. No cloud escalation is implemented; the independently installed Ollama runtime must also be configured local-only before use. Model tags alone are not proof of local provenance; verify local model and digest. The v1 response provider allowlist expands to fake/ollama; older Studio builds will reject Ollama replies. No change to LocalOriginPolicy or Kestrel listener.

## Windows reproduction

From repository root, stop existing Host/Studio processes and run:

```powershell
dotnet build Companion.slnx -c Release
dotnet test Companion.slnx -c Release --no-build --no-restore
Push-Location src/Companion.Web
npm.cmd ci
npm.cmd run lint
npm.cmd test
npm.cmd run build
Pop-Location
```

Run the existing browser/Production runner with default fake, per QUALITY-GATE.md. Do not mark the foundation gate complete merely because A1 passes.

For a real model, install Ollama and pull qwen3:8b manually only if approved. If already installed, skip installation. Exit the tray Ollama process before starting the explicit local-only server in a separate PowerShell:

```powershell
$env:OLLAMA_HOST = '127.0.0.1:11434'
$env:OLLAMA_NO_CLOUD = '1'
ollama serve
```

In another PowerShell, check runtime version, local model and binding. A pull requires internet and explicit owner action, and is not part of the smoke script.

```powershell
ollama --version
ollama list
ollama show qwen3:8b
Get-NetTCPConnection -LocalPort 11434 -State Listen
# Only if approved and model not present:
# ollama pull qwen3:8b
$env:ASPNETCORE_ENVIRONMENT = 'Development'
$env:Ai__Provider = 'ollama'
dotnet run --project src/Companion.Host -c Release --no-build --no-launch-profile
```

Verify cloud-disabled startup logs, local-only binding and model identity before sending non-private prompts. Disconnect WAN if practical without disrupting LAN. In a separate PowerShell:

```powershell
.\scripts\smoke-a1.ps1 -TurnsPerLocale 1
.\scripts\smoke-a1.ps1 -TurnsPerLocale 10
ollama ps
```

If execution policy blocks the downloaded script, use `Unblock-File -Path .\scripts\smoke-a1.ps1` after reviewing it. Record model digest, actual cold/warm status, latency, GPU headroom and human review of UK/PL/EN output. First request is not necessarily cold; verify with `ollama ps` beforehand. Explicit locale tests isolate model output from existing heuristic detection. Also use Studio to check Auto, tutor and explicit routing, Stop/Mute while pending, Cancel, and no physical output. To verify unavailable fallback, deliberately stop Ollama (not Host) then run ` .\scripts\smoke-a1.ps1 -TurnsPerLocale 1 -ExpectFallback`. Restart Host without `Ai__Provider` (or set it to `fake`) for existing smoke and browser regression. Keep both ports on loopback. No private prompts or model logs in Git.

## Historical implementation evidence and initial gate

- Baseline archive SHA-256 `2d8c45b6ddb52a4b1c201f575ff1d8de78d8f5a6cfda2d3431f3ac00098ec3c9`, archive comment `2cab9d1b5d3d21e1e7cc570c3374ebdb68879b9c`.
- Node v22.16.0: `npm test` passed 52/52. Standalone strict TypeScript 5.8.3 check of dialog contracts, session, API client and locale catalog passed; JSON schemas parsed. This is logic coverage, not a React build or browser integration.
- .NET SDK and Ollama unavailable in implementation environment. C# tests added, not run; no real inference or hardware measurements. npm dependencies not installed and registry DNS unavailable; full lint/typecheck/build/browser checks pending. PowerShell script not executed here.
- At implementation delivery, these checks remained open. The following owner-side evidence supersedes that initial checkpoint.

## Owner verification — 2026-12-16

Source: owner-side logs summarized in the A1 handoff (`03-VERIFICATION-AND-H2`); not a new inference run.

| Check | Result |
|---|---|
| Release build / xUnit | PASS, 142/142, zero failures or skips |
| React logic | 52/52 on Node 22.16.0 (handoff rerun) |
| Frontend build | Owner confirmed; dedicated post-A1 lint output not supplied |
| Browser and Production regression (fake) | 25 PASS lines; no page errors |
| Real explicit-locale warm turns | 30/30, 10 each UK/PL/EN; overall mean 820.3 ms |
| Unavailable fallback | 3/3, 2014/2004/2007 ms |
| Cold and following turns | 3/3, 4813/969/817 ms |
| Local-only / GPU | 127.0.0.1:11434; cloud disabled; qwen3:8b 100% GPU observed |

Repeated sky prompts measure basic stability, not diverse language quality. Auto-language identification, UK grammar, PL naturalness, persona/humor and full model digest remain outstanding. Initial 30-second timeout cause is unproven. Keep fake default, local privacy and no automatic LAN/cloud exposure. A1's reported acceptance does not close v0.1 or authorize H2 transport; shared contract and H1 gates remain.
