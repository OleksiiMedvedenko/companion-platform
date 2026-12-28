# README until 2026-12-27

Moved here unchanged on 2026-12-28. Development increments of the simulator, not instructions. Current: [README](../../README.md).

# Companion Platform

**Current checkpoint (2026-12-19):** local A1 and physical H2.8 transport feasibility passed; exact H1.2 RC recovered after the trial. Start with [engineering status](../STATUS.md), [physical evidence](../H2-PHYSICAL-EVIDENCE.md) and [current runbook](../WINDOWS-RUNBOOK.md). The development API and Ollama remain loopback-only; device WSS is separately authenticated and opt-in. The older simulator sections below are baseline smoke references.


Local-first, multilingual AI companion for simulated and physical desktop devices. The first increment targets the M5Stack StackChan K151 later; no device, API key, database or cloud account is required now.

**Current status:** v0.1 foundation, I-003. The initial local API smoke test passed; bounded ingress, output policy and a manual spontaneous behavior probe are ready for verification. No release gate has passed. See [engineering status](../STATUS.md) before extending the project.

## Development setup

Install [Git](https://git-scm.com/downloads) and the [.NET 10 SDK](https://dotnet.microsoft.com/en-us/download/dotnet/10.0). `global.json` requests SDK 10.0.405 or a later patch within that feature band. If only a different feature band is installed, install the matching SDK or review the SDK policy before changing it. The SDK is required, not just the runtime. Node, Docker, Python and firmware tooling are not required for this increment.

On Windows, the .NET SDK can also be installed using `winget install --id Microsoft.DotNet.SDK.10 --exact`; verify that the installed SDK matches `global.json`. Windows is the current development platform.

The repository-level `NuGet.Config` restricts package sources to nuget.org. User-level sources remain unchanged. Central Package Management is enabled and package versions are defined in `Directory.Packages.props`.

From the repository root:

```sh
git --version
dotnet --info
dotnet nuget list source
dotnet restore Companion.slnx
dotnet build Companion.slnx -c Release --no-restore
dotnet test Companion.slnx -c Release --no-build --no-restore
dotnet run --project src/Companion.Host/Companion.Host.csproj
```

In Visual Studio, set `Companion.Host` as the startup project. If restore still lists inherited sources, reload the solution and check `dotnet nuget list source --configfile NuGet.Config`.

The development launch profile selects `Development`. The host listens on `http://127.0.0.1:5080`; stop it with Ctrl+C. Do not bind it to a LAN address or expose it through a proxy. The development API is not authenticated. The default local bind, host filtering and origin checks are defense-in-depth for local testing, not a production security boundary.

## First simulator smoke test

In a second terminal at the repository root (on Windows PowerShell, use `curl.exe` instead of `curl`):

```sh
curl -i http://127.0.0.1:5080/health
curl -i http://127.0.0.1:5080/api/state
curl -i -H "Content-Type: application/json" --data-binary "@contracts/v1/examples/head-touch.json" http://127.0.0.1:5080/api/sim/events
curl -i -H "Content-Type: application/json" --data-binary "@contracts/v1/examples/head-touch.json" http://127.0.0.1:5080/api/sim/events
curl -i -H "Content-Type: application/json" --data-binary "@contracts/v1/examples/desktop-login.json" http://127.0.0.1:5080/api/sim/events
curl -i -H "Content-Type: application/json" --data-binary "@contracts/v1/examples/invalid-touch.json" http://127.0.0.1:5080/api/sim/events
```

Expected on a fresh process: health 200; initial guest state with mood/boredom 50; touch 200 `applied`, mood 58, boredom 45, `happy`/`blush`; repeated identical touch 200 `duplicate` with no reaction; login 200 `applied` with `greeting`; invalid zone 400. The fixed fixture IDs intentionally deduplicate; restart the host for a clean run or generate new IDs. `docs/http/companion.http` provides the same requests for an HTTP client.

The API returns semantic face reactions as JSON. A local expression lab and read-only state panel are available in Companion Studio (I-005.2); live event controls are planned. No sound, servo, camera, identity detection or real LLM calls occur. State is volatile and resets on restart. The only production route is health; simulation endpoints are mapped only in Development.

## I-003 smoke checks

Restart the Development host before running the script in a second PowerShell terminal:

```powershell
powershell -NoProfile -File .\scripts\smoke-i003.ps1
```

The script checks guest defaults, touch, command TTL metadata, duplicate suppression, mute, stop and resume. Normal events enter a bounded queue (64 pending slots); rejected admission returns 503. Stop and resume invalidate earlier output generations. Commands are semantic display requests, not physical actions.

To explore spontaneous behavior, send a touch, wait at least one minute, then send `simulation.idle_check` with an empty payload and a fresh UUID. Eligible checks may return `lookAround` or no reaction; cooldown expiry does not guarantee output. A failed eligible check records `lastIdleCheckAt` and returns `applied` with a null reaction/command. Repeat checks are limited to one every 30 seconds; after a spontaneous reaction, the minimum interval is 15 minutes. Mute and stop suppress spontaneity. There is no autonomous scheduler yet. See [ADR-0006](../adr/0006-contextual-spontaneity.md).

```powershell
$event = @{ v = 1; id = [guid]::NewGuid().ToString(); type = 'simulation.idle_check'; source = 'simulator'; ts = [datetime]::UtcNow.ToString('o'); correlationId = [guid]::NewGuid().ToString(); payload = @{} }
Invoke-RestMethod -Method Post -Uri 'http://127.0.0.1:5080/api/sim/events' -ContentType 'application/json' -Body ($event | ConvertTo-Json -Compress)
```

## I-004 — Local text dialogue

`POST /api/chat` is available only in the Development host. The fake provider returns a localized test reply, not generated conversation. Configure the `Personality` section in `src/Companion.Host/appsettings.json`; the host validates trait ranges and default locale on startup.

```powershell
curl.exe -H "Content-Type: application/json" --data-binary "@contracts/v1/examples/dialog-pl.json" http://127.0.0.1:5080/api/chat
powershell -NoProfile -File .\scripts\smoke-i004.ps1
```

Modes: `auto`, `ukrainian`, `polish`, `english`. Explicit mode overrides `tutorLocale`; auto detection uses conservative word markers. Pass the previous successful response's `language.lastReliableLocale` as `lastReliableLocale` for the next turn. Reset it on session changes. `allowHumor: false` selects a neutral fake reply. The Studio UI language is independent of dialogue routing.

Replies contain a correlation ID, language selection source, fake-provider text and semantic emotion. Mute/stop suppress replies; concurrent turns return 503. There is no stored conversation, real AI call, audio, tool execution or device command. See [ADR-0007](../adr/0007-local-dialog-and-personality.md) and [v1 contracts](../../contracts/v1/README.md).

## I-005 — Companion Studio

Start the Development host as above, then open a second terminal:

```powershell
cd src/Companion.Web
npm.cmd install
npm.cmd run lint
npm.cmd test
npm.cmd run build
npm.cmd run dev
```

Open http://127.0.0.1:5173. Node.js 24 LTS is recommended. Review and commit the npm-generated `package-lock.json`; subsequent installs use `npm ci`. The expression lab works without the backend. Live Simulation is the default view. It sends versioned simulated events through the loopback proxy and displays validated host state and fresh reaction commands; the Expression Lab is an independent preview. Choose Soft or Dot matrix in the face lab; disable motion for a static preview. When the host is not running, Vite may report ECONNREFUSED; retries back off to 30 seconds. Start Companion.Host on port 5080 to restore the state connection. The local text Conversation and read-only personality panel are available in Live Simulation. See [Studio README](../../src/Companion.Web/README.md) and [face design](../FACE-DESIGN.md).

With both servers running against a fresh Development host, run `powershell -NoProfile -File .\scripts\smoke-i0054.ps1` from the repository root. Restart the host before manual UI testing. If Windows blocks a trusted smoke script extracted from an archive, review the script and run `Unblock-File -Path .\scripts\smoke-i003.ps1` (or `smoke-i004.ps1` / `smoke-i0054.ps1`). Do not change machine-wide policy or override organization-managed settings.

## Repository structure

```text
companion-platform/
  Companion.slnx
  global.json
  Directory.Build.props
  Directory.Packages.props
  NuGet.Config
  AGENTS.md
  src/
    Companion.Domain/        # Pure state and deterministic behavior
    Companion.Application/   # Simulation use case and state ownership
    Companion.Host/          # HTTP contracts, endpoints, DI and configuration
    Companion.Web/           # React Studio and local expression lab
  tests/
    Companion.Tests/         # Domain, application and host-contract tests
  contracts/v1/              # JSON Schema and event fixtures
  docs/
    ROADMAP.md
    STATUS.md
    VERIFICATION.md
    HARDWARE-SETUP.md
    adr/
    http/
  .github/workflows/ci.yml
  CHANGELOG.md
```

Dependency direction: Host → Application → Domain. The test project references all three. Future Infrastructure contains real adapters and persistence; Companion.Web contains the React simulator; media and firmware are introduced only at their planned milestones. No empty projects or placeholder abstractions are needed now.

## Working agreements

Read [AGENTS.md](../../AGENTS.md), the [roadmap](../ROADMAP.md), [status](../STATUS.md) and [ADRs](../adr) before implementing. See [verification](../VERIFICATION.md) for recorded commands and [hardware readiness](../HARDWARE-SETUP.md) for the later device checklist. Update status and changelog in every increment. Keep development English, localized product content separate, and secrets/private inputs outside Git.

Future provider routing and the developer PC profile are documented in [AI architecture](../AI-ARCHITECTURE.md); no local model runtime is required for v0.1.

### Studio dialogue (I-005.5)

Run the Development host and Vite. In Live Simulation, scroll to Conversation. Chat uses the existing local fake provider; language, tutor and humor are per-turn controls. `GET /api/personality` shows the validated immutable host profile. No model credentials, voice or persistent memory are needed.

From the repository root, run `Unblock-File -Path .\scripts\smoke-i0055.ps1` after reviewing the downloaded script if PowerShell RemoteSigned blocks it, then `powershell -NoProfile -File .\scripts\smoke-i0055.ps1`. Do not change company-managed execution policy. The host must be unmuted and resumed; do not interact with the live simulator during the script. See `docs/VERIFICATION.md`.


### Integration verification (I-005.6)

See [Quality gate](../QUALITY-GATE.md) for the full check sequence, optional local Playwright setup, expected evidence and release blockers. Stop the running host and Studio preview before executing the integration runner; it starts fresh local processes on 5080/4173 and cleans them up. Clear Session works offline; idle receipts distinguish quiet checks from emitted commands. No real voice or hardware is required for this gate.

## Engineering documentation

Start with [docs/README.md](../README.md) for the canonical documentation index. Private local notes, archived handoffs and raw diagnostic logs belong in ignored `docs/_local/`, not in commits.
