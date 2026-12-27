# Companion Studio

The control panel of the robot. Pages and rules: [STUDIO-HUB](../../docs/STUDIO-HUB.md). The simulated events of the former Live view are in Settings, the former expression lab is the page Emotions, the former Tests view is Checks.

## Development

Node.js 24 LTS recommended (22.12+ in the 22.x line also supported). From the repository root, start the .NET Development host:

```powershell
dotnet run --project src/Companion.Host
```

In a second terminal:

```powershell
cd src/Companion.Web
npm.cmd install
npm.cmd run lint
npm.cmd test
npm.cmd run build
npm.cmd run dev
```

Open http://127.0.0.1:5173. For the first install, `npm install` generates `package-lock.json`; review and commit it with the web files. Subsequent installs use `npm ci`. Do not commit `node_modules` or `dist`. The `npm.cmd` form avoids PowerShell script execution-policy issues on Windows. On macOS/Linux use `npm`.

Live Simulation reads `/api/state` and posts `/api/sim/events` through the local Vite proxy. It shows real guest/simulation status, command receipts and short-lived visual reactions. Expression Lab is independent and works offline; switching views discards in-flight live output and releases preview audio. Conversation connects to the existing fake provider through the same local proxy. The backend remains on port 5080. ECONNREFUSED in Vite indicates the host cannot be reached; retries back off from 5 to 30 seconds and return to 2.5 seconds after recovery. No dependency changes in I-005.4; use the existing lockfile. Node 26 passed I-005.1 on the developer machine but is outside the declared support range; Node 24 LTS remains recommended. Keep both servers loopback-only; do not use `--host 0.0.0.0`.

## Structure

- `app`: composition and locale selection.
- `features/hub`: menu, state bar with Stop, and the pages.
- `features/face`: compatible cubic pose model, deterministic frame animation, Canvas renderer (Soft / Dot matrix), lifecycle hook and preview controls.
- `features/host`: live session, reaction eligibility/mapping, polling and event controls.
- `contracts` / `services`: runtime-validated state/event contracts and HTTP client.
- `localization`: EN/PL/UK catalogs, independent of dialogue language.
- `styles`: shared Studio layout; face component uses a CSS module.
- `tests`: deterministic model/contract/catalog tests.

See `../../docs/FACE-DESIGN.md` and `../../docs/STATUS.md` for design and next steps.

## Speech preview (I-005.3)

Choose EN or PL, then Play voice sample. The bundled audio is synthetic test material, not the final voice. Both styles use the same live waveform envelope; Dot Matrix is the default. Stop or reset to end playback; hiding the tab also stops it. Motion-off and reduced motion keep a static face. No host or API key is needed. Observe Sad for the tear and water rings. The final UK/PL/EN voice and timed visemes remain v0.3.

Formatting: four spaces, double quotes, semicolons and readable JSX. The optional `.prettierrc.json` matches the Studio convention; no formatter dependency is required to build.

## Live simulation (I-005.4)

Open Live Simulation with the Development host running. Touch the face (choose zone 1–3), simulate PC login, or request an idle evaluation. Host cooldowns and context determine the outcome; idle evaluation can intentionally produce no command. Mute permits visual reactions; Stop clears the face and blocks new events until Resume. The command deadline is at most 2 s; the persistent host emotion remains visible in metrics, not replayed as an old animation. Stop may supersede a pending normal event; Resume waits for requests to settle. If confirmation fails, check host status, do not automatically retry. No physical commands or automatic speech.

From the repository root with both processes running against a fresh host: `powershell -NoProfile -File .\scripts\smoke-i0054.ps1`. Restart the host afterward before UI testing. Exact local origins 5173/4173 are allowed only by the Development host; do not broaden them. Run lint, tests and build with the existing lockfile. See ADR-0011.

## Dialogue (I-005.5)

The Live view includes a localized Conversation panel, automatic or explicit response language, optional tutor locale, humor toggle and a read-only personality profile. Up to 30 confirmed turns stay in browser memory; clear or switch to Expression Lab to reset. No transcript is sent or persisted. Mute, Stop, Cancel and connection loss prevent new or stale replies. The face remains host-command driven. Full voice and mutable profile settings are deferred. Run the existing npm checks and the I-005.5 smoke script before committing.


## Quality and integration (I-005.6)

Idle receipts retain the outcome of the last probe after any transient animation expires. `Applied` without a command is a successful evaluation that chose no action. A command accepted for display is not a hardware acknowledgement. See `../../docs/QUALITY-GATE.md` for automated browser checks and the narrow-layout/keyboard review. The browser test dependency is isolated in `tests/browser/requirements.txt`; runtime npm dependencies are unchanged.

## Robot tests (task 2.7)

Run `scripts/Start-CompanionSimulator.ps1` from the repository root and open http://127.0.0.1:5173/#tests. The Tests view checks connection, head touch, one photo and Stop. Each press allows one capability and turns it off at the end. The logic is in `features/tests/robotTests.ts` and has no browser dependency; `server/capabilities.mjs` holds the strict bridge rules. Photos stay in memory and are revoked on expiry, Stop, disconnect or leaving the view. Simulator results say nothing about the hardware.
