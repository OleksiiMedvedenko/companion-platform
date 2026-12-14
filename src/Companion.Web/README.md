# Companion Studio

I-005.2 — Expressive Face and local expression lab.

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

The expression lab works independently of the host. The state panel reads `/api/state` through the local Vite proxy, shows the actual guest/simulation status, and clears stale state when the host is unavailable. The UI does not send events or chat requests in this increment. The backend remains on port 5080. ECONNREFUSED in Vite indicates the host cannot be reached; retries back off from 5 to 30 seconds and return to 2.5 seconds after recovery. No dependency changes in I-005.2; use the existing lockfile. Node 26 passed I-005.1 on the developer machine but is outside the declared support range; Node 24 LTS remains recommended. Keep both servers loopback-only; do not use `--host 0.0.0.0`.

## Structure

- `app`: composition and locale selection.
- `features/face`: compatible cubic pose model, deterministic frame animation, Canvas renderer (Soft / Dot matrix), lifecycle hook and preview controls.
- `features/host`: read-only state polling and status panel.
- `contracts` / `services`: runtime-validated state contract and HTTP client.
- `localization`: EN/PL/UK catalogs, independent of dialogue language.
- `styles`: shared Studio layout; face component uses a CSS module.
- `tests`: deterministic model/contract/catalog tests.

See `../../docs/FACE-DESIGN.md` and `../../docs/STATUS.md` for design and next steps.

## Speech preview (I-005.3)

Choose EN or PL, then Play voice sample. The bundled audio is synthetic test material, not the final voice. Both styles use the same live waveform envelope; Dot Matrix is the default. Stop or reset to end playback; hiding the tab also stops it. Motion-off and reduced motion keep a static face. No host or API key is needed. Observe Sad for the tear and water rings. The final UK/PL/EN voice and timed visemes remain v0.3.

Formatting: four spaces, double quotes, semicolons and readable JSX. The optional `.prettierrc.json` matches the Studio convention; no formatter dependency is required to build.
