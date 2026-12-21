# Foundation quality gate

**Checkpoint note (2026-12-16):** Historical I-006 criteria retained. A1 later reached 142/142 xUnit and 52/52 React logic tests; see [VERIFICATION](VERIFICATION.md) for evidence and remaining gaps. The original counts below are checkpoint values, not the current expected test count. v0.1 is still not released.


Increment I-005.6 | Target release v0.1 | Owner: project developer

## Evidence to collect

| Area | Required result | Current evidence |
|---|---|---|
| .NET | Release build and all xUnit cases pass (117 expected) | Windows Release build and 117/117 xUnit passed (2026-12-14) |
| Studio | lint, typecheck, production build and 50 logic tests pass | Windows lint, typecheck, Vite production build and 50/50 logic tests passed; supported Node 24 clean-install evidence pending |
| Live integration | I-003, I-004, I-005.4, I-005.5 smoke scripts pass | 12/12 + 12/12 + 15/15 supplied; I-005.5 pending |
| Manual dialogue | Nine acceptance scenarios | 9/9 developer confirmed on 2026-12-14 |
| Browser and isolation | Integration runner passes on actual built applications | Full runner passed: 25 PASS lines, including Development browser coverage and Production isolation; zero browser page errors |
| Dependencies | Committed lockfile, Node 24, reviewed audit | Pending |
| Accessibility | Keyboard, focus, translated layouts, reduced motion | Automated keyboard, three 320 px layouts and reduced motion passed; remaining manual review pending |
| CI | Green .NET, Web and Integration workflows on candidate commit | Pending |

## Local verification

Use Node.js 24 LTS for release evidence. Node 26 worked in the initial Studio test but is outside the declared range; do not broaden the range without compatibility evidence. Review the installed versions and lockfile before release. ESLint 9.39.5 was reported deprecated; review the migration and compatibility at the dependency checkpoint, do not upgrade implicitly in an unrelated patch. The earlier clean npm audit does not establish current status. No package versions were changed by this increment.

From the repository root:

```powershell
dotnet build Companion.slnx -c Release
dotnet test Companion.slnx -c Release --no-build --no-restore
cd src/Companion.Web
npm.cmd ci
npm.cmd run lint
npm.cmd test
npm.cmd run build
npm.cmd audit
cd ../..
git ls-files src/Companion.Web/package-lock.json
git ls-files src/Companion.Web/src/assets/speech/*.wav
```

If the lockfile is not yet committed, review the existing npm-generated lockfile and include it before pushing. If it does not exist, generate it with `npm install` on supported Node, review the resolved versions and then repeat `npm ci`. The two existing synthetic speech WAVs must also be tracked; the narrow ignore exceptions do not permit committing other recordings. Do not suppress advisories or run a blanket `npm audit fix --force`; record and triage advisories by impact. On Linux/macOS use `npm`.

For I-005.5 smoke, start the Development host and Vite dev server and ensure output is enabled. Review the script, unblock it if permitted by local policy, and run from the root:

```powershell
Unblock-File -Path .\scripts\smoke-i0055.ps1
powershell -NoProfile -File .\scripts\smoke-i0055.ps1
```

## Automated browser and Production checks

The Expression Lab playback check intercepts the two voice synthesis requests
with the tracked synthetic EN/PL WAV fixtures. It verifies browser decoding,
playback and Stop without requiring voice models on the CI runner. Real local
synthesis and listening quality require a separate configured-host check.

Integration CI builds both applications with .NET 10 and Node 24, installs Python 3.12 and the pinned test-only Playwright dependency, then runs the browser suite. No Python media runtime is introduced. CI uploads local logs and screenshots as evidence.

To reproduce locally with Python 3.12 installed, from the repository root after building both applications, stop the host and Vite preview. Ports 5080 and 4173 must be free. Vite preview serves the generated `dist` directory; rebuild Studio after applying any patch. The runner checks the I-005.6 screen marker and prints the actual idle response outcome and receipt on failure:

```powershell
cd src/Companion.Web
npm.cmd run build
cd ../..
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r tests/browser/requirements.txt
.\.venv\Scripts\python.exe -m playwright install chromium
.\.venv\Scripts\python.exe scripts/verify-i0056.py
```

The runner starts only fresh loopback processes, terminates its own children in cleanup, and does not modify user files. It tests the actual production-built Studio with Development backend, localized dialogue and controls, 320-pixel layout, reduced motion, offline Clear Session, recovery and Production endpoint isolation. Inspect `artifacts/i0056/` if it fails. No live model or physical device is involved. Do not mark the gate passed on a source-only check.

## Manual accessibility and presentation review

- Use Tab/Shift+Tab, Enter and Space for view selection, petting, form controls and session clearing. Focus should remain visible. Inspect contrast and accessible names, especially selected and disabled controls.
- Check EN, PL and UK at 320 px, tablet and desktop widths; no clipped controls, unreadable diagnostics or horizontal page scroll. Inspect long text and browser zoom at 200%.
- Confirm motion preference and motion toggle stop animation; confirm local voice sample can be stopped and releases audio when leaving the lab. No automatic audio playback.
- Confirm blocked idle receipt, eligible quiet receipt and command acceptance through deterministic tests. Do not require a live random reaction on demand; the positive live observation remains open and does not imply a failed random probe.
- Confirm that offline clearing removes the transcript, draft and previous language without issuing a host request. Do not confuse client history with persistent AI memory.

## Release decision

I-006 reviews the above evidence and the v0.1 roadmap gate. Keep FACE-001 (timed mouth cues and voice quality), BEH-001 (playful repeated touch), autonomous behavior and AI-001–008 in their planned milestones. No firmware, cloud AI, local model installation, voice selection or tag is part of I-005.6. A positive UI review does not replace CI or hardware verification.


### I-006 review — 2026-12-14

The Windows application checks and full browser runner passed after rebuilding Studio and stopping the running host. The earlier idle assertion failure is not reproduced; its original cause is not established. The intervening busy-port rejection was resolved by stopping the existing backend. No application change was needed for the successful rerun.

Release decision: hold the tag until supported-toolchain/dependency evidence, the dedicated I-005.5 smoke output, remaining manual review and CI results are recorded. The browser suite is not a full accessibility audit. Hardware and real voice are outside v0.1.
