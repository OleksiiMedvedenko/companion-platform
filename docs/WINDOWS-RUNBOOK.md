# Windows development runbook
## Combined local startup

From the repository root in the usual same-user PowerShell session run

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-CompanionAll.ps1
```

This starts a private Ollama server on 127.0.0.1:11435 with cloud disabled
and models on D:, then Host and Studio. The default is gemma4:26b-a4b-it-qat (16 GB,
18 layers on the graphics card, the rest in RAM). `-Model qwen3.5:9b` starts the previous, smaller one.
The ordinary Ollama service on 11434 is left alone. An occupied Companion port
causes startup to stop without terminating the existing listener.

Ollama launches enable contextual spelling when installed. Look for
`Local context worker is ready.` before checking repairs. Use
`-NoContextualText` for comparison. Missing data leaves the original
dialogue text intact. For installation, see [CONTEXTUAL-TEXT](CONTEXTUAL-TEXT.md).
Enable Read new replies aloud after clearing the session. This warms
the local Ukrainian voice when applicable.

Open http://127.0.0.1:5173. Ctrl+C stops the processes owned by the launcher.
After a robot cold boot, add `-Connect` to provision H213 on COM3 and follow
the physical LCD prompt. Use `-Port COM4` if needed. No firmware is flashed.
Existing private gateway and operator profiles are still required.


## Active H2.13 Stable operation

From the repository root in same-user elevated PowerShell, with USB attached after cold boot:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-Companion.ps1 -AiProvider fake -Connect -Firmware H213 -Port COM3
```

Hold/release LCD as prompted for private volatile Wi-Fi pairing. Existing protected pairing profile is reused; do not re-enter or log credentials. Open http://127.0.0.1:5173 → Companion. Arm display explicitly, choose expression, wait for finish; use Stop when done. Once paired, ordinary communication is Wi-Fi/WSS; USB is needed for provision/diagnostic access or power only if not otherwise powered. Disconnecting a cable that supplies power is a reboot; provision again on cold boot. Restart Host/Studio without -Connect when the device is already provisioned; Ctrl+C stops the combined children (independent cleanup verification still open). Do not use prior H29/H212 install/acceptance scripts or Arduino Upload. Do not reset a pending trial. See H213-EFFECTS for historical evidence, not daily flash commands.

## Storage rule (owner instruction)

All new large backups, firmware readbacks, app/ELF/map or build archives, test staging, logs and model assets belong on the D: data drive, outside Git. Default sibling paths KoKoBackup and KoKo-Temp under the project parent. Use per-process TEMP, TMP and TMPDIR pointing at a D: folder for test/build tools; do not modify global Windows environment, system ACLs, system drive or OS trust stores unless separately approved emergency work. Existing protected user profile pairing remains unchanged. Existing C: recovery is read-only until separate verified migration; never delete the only recovery copy. Before any new hardware tool, confirm its output location, available space, scope and exact recovery. Stop rather than silently fall back to C:.

Example process-scoped temporary directory:

```powershell
$tmp = "D:\Olek\my projects\Assistant_Koko\KoKo-Temp\test-tmp"
New-Item -ItemType Directory -Force $tmp | Out-Null
$env:TEMP = $tmp
$env:TMP = $tmp
$env:TMPDIR = $tmp
```

## 1. Baseline development and regression

Stop Host (Shift+F5 in VS) and Vite (Ctrl+C in VS Code) before integrated runner. Backend build and tests (executed, final owner 142/142):

```powershell
# Run from the repository root.
dotnet build Companion.slnx -c Release
dotnet test Companion.slnx -c Release --no-build --no-restore
```

Frontend (owner built in VS Code; exact post-A1 lint log not supplied, Node logic tests independently rerun):

```powershell
cd src/Companion.Web
node --version
npm.cmd --version
# Only for initial clean dependency installation with lockfile:
npm.cmd ci
npm.cmd run lint
npm.cmd test
npm.cmd run build
# Dependency audit: release checkpoint, no confirmed output in conversation.
npm.cmd audit
cd ../..
```

Use supported Node ^22.12 or ^24 (24 LTS preferred) and .NET global.json 10.0.405 latestPatch. Historical I-005.1 used npm install; Node 26 was outside declared engines. Do not update lockfile or SDK blindly. For manual Studio, `npm.cmd run dev` from src/Companion.Web, open http://127.0.0.1:5173/. Start Host in Visual Studio or:

```powershell
$env:ASPNETCORE_ENVIRONMENT = 'Development'
$env:Ai__Provider = 'fake'
dotnet run --project src/Companion.Host -c Release --no-build --no-launch-profile
```

## 2. Original HTTP smoke scripts, in order

Actual script sources are copied byte-for-byte in `reference/current-repository/scripts/`; run from actual repo, not from handoff directory. They depend on actual Host, Studio and fixtures. Review source before Unblock-File. Start fresh Host for scripts with state assertions, reset between scripts; I-003/I-004 use direct :5080, I-0054/I-0055 proxy :5173, fake provider for dialogue regression. Owner evidence: I-003 12 PASS, I-004 12 PASS, I-0054 15 PASS. I-0055 dedicated smoke result not supplied (manual 9/9 passed).

```powershell
Unblock-File -Path .\scripts\smoke-i003.ps1
powershell -NoProfile -File .\scripts\smoke-i003.ps1
# Restart Host before next stateful suite if needed.
Unblock-File -Path .\scripts\smoke-i004.ps1
powershell -NoProfile -File .\scripts\smoke-i004.ps1
# Start Vite and restart Host, no UI interactions before I-0054.
Unblock-File -Path .\scripts\smoke-i0054.ps1
powershell -NoProfile -File .\scripts\smoke-i0054.ps1
# Dedicated check not yet evidenced; use fresh fake Host.
Unblock-File -Path .\scripts\smoke-i0055.ps1
powershell -NoProfile -File .\scripts\smoke-i0055.ps1
```

I-0054 initial failure `Fresh host state via Studio proxy (restart host first)` resolved by restarting Host, not changing code. Diagnostics:

```powershell
Invoke-RestMethod http://127.0.0.1:5080/api/state
Invoke-RestMethod http://127.0.0.1:5173/api/state
```

Fresh state revision 0, mood 50, boredom 50. Manual test Live Simulation: touch, repeated touch, login, idle probe, mute, stop, resume, lab isolation, offline recovery. Idle `Suppressed` means policy/timing; `Applied` may have no command due to random quiet outcome. Do not force a reaction. Prior policy described min inactivity 60s, interval 30s, spontaneous cooldown 15m, probability 5+0.15*boredom percent; verify current implementation before changing.

## 3. Python / Playwright browser verification (executed)

Initial setup once:

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r tests/browser/requirements.txt
.\.venv\Scripts\python.exe -m playwright install chromium
```

Playwright pinned 1.57.0; Chromium 143.0.7499.4 build 1200 downloaded; greenlet/pyee/typing-extensions installed. Pip upgraded 23.2.1→26.3.1 (optional):

```powershell
.\.venv\Scripts\python.exe -m pip install --upgrade pip
```

Unquoted absolute path with spaces caused an unquoted path containing spaces not recognized; use relative path above or call operator `& 'full path'`. `-m` by itself is not a command. DEP0169 Chromium install warning did not block installation.

Build both Host and React first; runner uses built DLL and `dist`. Stop running Host and Vite; it starts/cleans its own processes. Check actual ports 5080, 4173 (and 5173 if Vite dev is running):

```powershell
Get-NetTCPConnection -LocalPort 5080,4173,5173 -State Listen -ErrorAction SilentlyContinue
$env:Ai__Provider = 'fake'
.\.venv\Scripts\python.exe scripts/verify-i0056.py
```

Owner initially failed to find `Idle check blocked by policy or timing.`; patch I-005.6.1 improved diagnostic and rebuilding frontend was required. Next failed `Port 5080 is already in use`; stop own Host. Then 25 PASS lines and no page errors, again after A1. Screenshot on failure at artifacts/i0056/failure.png. Do not kill unknown processes. Identify a listener via `Get-NetTCPConnection -LocalPort 5080 -State Listen | ForEach-Object { Get-Process -Id $_.OwningProcess }` and stop only confirmed own process. CI runner issue earlier remains to recheck; no passing remote CI run supplied.

## 4. A1: install/start Ollama only if needed

Owner has installed Ollama 0.40.22, qwen3:8b ID 500a1f067a9f, 5.2 GB on disk. No repeat install or pull needed. Previously given installation commands (manual approval required):

```powershell
winget install Ollama.Ollama
ollama pull qwen3:8b
ollama --version
ollama list
ollama ps
nvidia-smi
```

Exit Ollama Windows tray app (Quit Ollama) before explicit local-only launch. Separate Windows PowerShell (not the Host terminal):

```powershell
$env:OLLAMA_HOST = '127.0.0.1:11434'
$env:OLLAMA_NO_CLOUD = '1'
ollama serve
```

Leave terminal open. Owner startup confirmed cloud disabled true, loopback and CUDA RTX 4070. Never expose 11434. In another terminal, `Get-NetTCPConnection -LocalPort 11434 -State Listen -ErrorAction SilentlyContinue`. If CLI unavailable in VS because PATH is stale, use HTTP API:

```powershell
Invoke-RestMethod http://127.0.0.1:11434/api/ps | ConvertTo-Json -Depth 5
```

Launch Host in separate VS Developer PowerShell with provider selected; do not leave `Ai__Provider=fake` inherited from regression:

```powershell
$env:ASPNETCORE_ENVIRONMENT = 'Development'
$env:Ai__Provider = 'ollama'
dotnet run --project src/Companion.Host -c Release --no-build --no-launch-profile
```

Studio may run independently as before. Validate provider via `Invoke-RestMethod http://127.0.0.1:5080/api/personality`. A1 smoke calls Host directly; frontend is not required for this script. If launching from VS UI, check launch-profile/env configuration, avoid starting two Hosts.

## 5. Direct model performance diagnosis (executed)

```powershell
$body = @{
    model = 'qwen3:8b'
    stream = $false
    think = $false
    messages = @(@{role='user'; content='Why is the sky blue? Answer briefly in English.'})
    options = @{num_ctx=4096; num_predict=128}
    keep_alive = '5m'
} | ConvertTo-Json -Depth 8
$result = Invoke-RestMethod -Uri 'http://127.0.0.1:11434/api/chat' -Method Post -ContentType 'application/json' -Body ([Text.Encoding]::UTF8.GetBytes($body)) -TimeoutSec 180
$result.message.content
'Total seconds: ' + ($result.total_duration / 1e9)
'Loading seconds: ' + ($result.load_duration / 1e9)
'Generation seconds: ' + ($result.eval_duration / 1e9)
```

Owner measured total 0.8898143 s, load 0.0041942 s, generation 0.731317 s, 100% GPU. First initial Host request timed out at 30009 ms; after direct model test, three Host responses completed 997/658/573 ms. Exact initial timeout cause unproven.

## 6. A1 real smoke, fallback, cold start — executed

Developer PowerShell in repository root, Host running Ollama provider:

```powershell
Unblock-File -Path .\scripts\smoke-a1.ps1
.\scripts\smoke-a1.ps1 -TurnsPerLocale 1
.\scripts\smoke-a1.ps1 -TurnsPerLocale 10
```

30/30 explicit locale turns completed. Smoke verifies actual outcome, provider, guest/correlation, locale/source, neutral/happy, text bound, unchanged state revision/generation. Repeated same sky prompt does not measure broad language quality. Manual Auto conversation exposed language-ID and persona issues.

Fallback test: stop ONLY Ollama; leave Host running. Use Quit Ollama from tray or Ctrl+C in explicit `ollama serve` terminal. Killing PID 29556 caused access denied in VS, then tray restarted server PID 31820; do not blindly use stale PIDs. Verify no listener:

```powershell
Get-NetTCPConnection -LocalPort 11434 -State Listen -ErrorAction SilentlyContinue
```

Only after empty result:

```powershell
.\scripts\smoke-a1.ps1 -TurnsPerLocale 1 -ExpectFallback
```

All 3 fallback turns passed (2014/2004/2007 ms). Previous `expected=fallback actual=completed` was because Ollama still running. A1.1 replaced only test script; no backend restart required.

Cold start: start explicit Ollama server again with local-only variables as section 4. Check `api/ps` empty. If a model is loaded, `ollama stop qwen3:8b` from terminal where CLI is available (does not delete model). Then Host smoke without fallback:

```powershell
Invoke-RestMethod http://127.0.0.1:11434/api/ps | ConvertTo-Json -Depth 5
.\scripts\smoke-a1.ps1 -TurnsPerLocale 1
```

Owner observed empty models then 4813/969/817 ms and success. Finally stop Host and Vite, run section 1 and 3 regression with fake. Owner passed 142 tests and all 25 browser lines. To restore real AI later start Host with `Ai__Provider=ollama` explicitly; environment changes only affect future processes.


## Firmware

Use the pinned current Guard configuration and compile-only script in [firmware README](../firmware/README.md). Historical OPI commands are superseded by QSPI (`PSRAM=enabled`). A successful build is not deployment approval. Never use standard Arduino Upload or the merged image for the factory layout. Do not re-run the original empty-slot staging or selection scripts.

## Offline audit (no hardware I/O)

```powershell
py -3.12 .\firmware\tools\Audit-KoKoH1-Offline.py --self-test
# Use the actual local reviewed stage and saved OTA metadata paths:
py -3.12 .\firmware\tools\Audit-KoKoH1-Offline.py --stage-dir '<stage directory>' --metadata '<saved OTA metadata file>'
```

The owner already passed this audit. Optional full post-boot snapshot comparison remains open. No repeat is required solely for documentation changes. See [H1 physical evidence](H1-PHYSICAL-EVIDENCE.md).

## 2026-12-18 | Computer voice and short H1.2 RC observation

From the repository root with the existing Windows dependencies, local models and A1 configuration:

```powershell
py -3.12 -B .\scripts\start-voice-studio.py
```

This helper starts missing Ollama, Development Host and Studio in separate windows. It checks loopback ports, prefers installed qwen3:8b then qwen3:4b, performs no pull and uses the existing .NET restore. Use only with known local services. Occupied ports are left alone. An existing Ollama process retains its settings, so verify local-only configuration before use. An existing fake Host stays fake. To switch, close only your own Host and rerun. Use Ctrl+C in windows started for this test when done.

Open http://127.0.0.1:5173/ in Live. Confirm the provider, choose the reply language, select an exact local voice and try the sample. Enable new replies. Send a short greeting. Check local Stop and Mute during playback. Resume and unmute should not replay anything. Clear resets opt-in. Repeat with another installed language. If no voice matches, keep the text and report the visible voice names. No network TTS fallback.

For a separate optional observation connect Companion on COM3, close other serial monitors and use:

```powershell
py -3.12 -B .\scripts\check-h1-live.py
```

After the first VALID sample tap the LCD three times about three seconds apart. Observe blinking and facial changes yourself. The reader requests no reset, sends no bytes and does not invoke esptool. Opening USB serial can still affect line state on some drivers. It expects at least five samples spanning 19 seconds, monotonic uptime, positive memory counts, three admitted taps and PASS within 55 seconds. A gap, rollover or failure stops the observation. No reinstall, confirmation gesture or recovery command is part of this test.

### H1 LCD clarification (2026-12-18)

The touch update ZIP is executable by Python from KoKo-Temp. It resolves the sibling companion-platform directory, backs up files, updates the source and launches the passive COM3 check. A repeat with identical files skips the patch and reruns the monitor. Close other COM3 monitors first. It does not start the Host or install firmware.

Tap the illuminated face on the physical K151 with a fingertip for about 0.2 s, release fully and wait 3 s. Repeat for three total taps. The local diagnostic happy pose lasts about 1.5 s. A fresh touch has a 30 ms debounce and a 2 s cooldown. Neither Studio view transmits an input to H1. The top sensor is outside this test. Each admitted tap prints LCD TAP immediately. If telemetry continues without taps, report whether the on-device face changes and whether a tap line appears. Do not infer sensor failure solely from missing taps.

## H2 completed trial and current local usage (2026-12-19)

H28 physical feasibility passed and the exact H1 flash was restored. No further H27/H28 boot or deployment is approved; the trial tools remain as reviewed historical evidence. See [H2 physical evidence](H2-PHYSICAL-EVIDENCE.md) and [archived H2 trial procedures](history/H2-TRIAL-RUNBOOK.md). Do not use ordinary Arduino upload or a merged image. The H1.2 RC is the current recovered baseline; it does not connect to the gateway. Use existing H1 read-only serial observation if physical confirmation is needed.

To stop local development Host, press Ctrl+C in its own terminal. If the device is not being tested, disable only the project-specific `KoKo-Gateway-5081` rule (administrator PowerShell). Retain rather than delete the rule; re-enable only for the verified home interface and address after a new device trial is approved. Do not change Windows Public profile, firewall default policy, VPN or router settings. The previous TCP Query User conflict resolution is documented in physical evidence. Never expose :5080 or :11434 to LAN. Never use `curl -k`, disable TLS validation or install the private CA in system trust.

The local private pairing directory under `%USERPROFILE%\KoKoBackup` contains owner-bound gateway/operator/device identities and an optional Windows DPAPI-protected `wifi.json`; it is not repository content, not a portable backup, and must not be shared. Preserve it locally. `Start-Companion.ps1` renews it when less than 2 days are left (`renew-pairing.py`): the previous folder stays as `H27-private-replaced-<UTC time>`, and the robot needs a restart and one USB pairing. Future permanent device provisioning/storage requires its own safety decision.

For H2 offline regression use the contract README and existing `scripts/verify-h2-gateway.py`, `scripts/verify-h2-session-host.py` and `scripts/verify-h2-wss-mock.py` after reading their arguments. They use local mocks/loopback or compile-only paths. No hardware upload. Do not apply a historical ZIP to a newer checkout.
