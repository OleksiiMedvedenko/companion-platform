# Verification log — I-001

Date: 2026-12-13. Static checks completed; runtime verification pending.

## Baseline checks

| Command | Observed result |
|---|---|
| `git --version` | Git 2.47.3. |
| `node --version` | v22.16.0. |
| `npm --version` | 10.9.2. |
| `python --version` | Python 3.13.5 (static checks only; not a runtime dependency). |
| .NET restore, build and test | Pending verification; no successful execution recorded. |
| Python JSON/JSON Schema validation (Draft 2020-12 + format checker) | Schema valid; head-touch and desktop-login examples accepted; invalid-touch example rejected as expected. All JSON files parsed. |
| Python XML/YAML structural checks | Four project XML files and central props parsed; all project references resolve; solution contains exactly four projects; Domain has no project references; workflow YAML parses with push/PR triggers. Static checks only. |

CI is configured; remote execution pending. Compilation and test results remain open.

## Test source inventory

| Area | Declared cases | Scope |
|---|---:|---|
| Domain | 6 | Initial guest/sim state, touch, cooldown, separate greeting, score clamp, unknown event. |
| Application | 7 | Replay, conflict, host clock, suppressed replay, concurrency, FIFO eviction, cancellation. |
| Host validator | 16 | Valid touch/login, seven invalid payload rows, invalid envelope, six timestamp rows. |
| Host JSON options | 4 | Duplicate, numeric string, unknown and wrong-case properties. |
| Total | 33 | Not executed. |

## Reproduction on a developer machine

Follow the README. First `dotnet restore Companion.slnx`, then build and test. Generate dependency lockfiles with `dotnet restore Companion.slnx --use-lock-file`; review and commit the files before changing CI to `dotnet restore Companion.slnx --locked-mode`. Review `dotnet list Companion.slnx package --vulnerable --include-transitive` and applicable licenses. CI action tags are versioned but not immutable SHA-pinned in this first increment; review and pin before release.

Run the README smoke requests on a fresh Development instance. Also send a valid event with the same ID but a changed payload and expect 409 without a reaction; send a request with an untrusted Origin and expect 403. Verify unknown/duplicate fields, body-size limit and error responses. Stop the instance. For a Production check, use `dotnet run --project src/Companion.Host/Companion.Host.csproj --no-launch-profile -- --environment Production`; health should remain 200, state and simulation routes should return 404. Ensure the port is not exposed outside loopback. These are acceptance expectations, not observed results.

No npm, Python media, firmware, physical safety, hardware, cloud, latency, UI or language-gate tests were run. They are outside this increment's implementation scope.

## I-002 — Package restore configuration

| Check | Result |
|---|---|
| Initial Visual Studio restore | NU1507: multiple package sources configured. |
| Repository NuGet configuration | XML and source mapping checked statically. |
| `dotnet nuget list source` | Pending; expect only nuget.org enabled. |
| `dotnet restore Companion.slnx --force` | Pending. |
| `dotnet build Companion.slnx -c Release --no-restore` | Pending. |
| `dotnet test Companion.slnx -c Release --no-build --no-restore` | Pending. |

Set `Companion.Host` as the startup project after a successful build. If the project XML diagnostic persists, compare `Companion.Host.csproj` with the baseline file and reload the solution.

## I-002 — Local API evidence (2026-12-13)

Developer-reported successful request: `POST /api/sim/events` with `contracts/v1/examples/head-touch.json` against `127.0.0.1:5080`.

Observed response: `applied`, mood 58, boredom 45, emotion `happy`, revision 1, guest/simulated modes, reaction `happy` / `blush`. Host startup and the initial touch slice are verified. Full restore/build commands and xUnit result counts are not recorded; full-suite verification remains pending.

## I-003 — Verification (2026-12-14)

| Check | Result |
|---|---|
| JSON Schema fixtures, XML/project references and whitespace | Passed: 8 valid fixtures accepted, invalid touch rejected, mismatched idle emotion rejected, project references resolved and `git diff --check` clean. |
| `dotnet restore Companion.slnx` | Pending. |
| `dotnet build Companion.slnx -c Release --no-restore` | Pending. |
| `dotnet test Companion.slnx -c Release --no-build --no-restore` | Pending. |
| `powershell -NoProfile -File .\\scripts\\smoke-i003.ps1` | Pending; fresh Development host required. |
| Production route isolation | Pending. |

Unit cases cover admission pressure, FIFO, cancellation, expiry, generation invalidation, stop/mute precedence, command TTL, idle eligibility, weighted probability and duplicate suppression. Random-policy cases use controlled samples rather than statistical assertions or sleeps. An eligible idle probe may legitimately produce no reaction. No physical device or autonomous scheduler is part of this verification scope.

Test inventory: 32 facts and 27 inline theory rows (59 declared cases). Execution pending.

## I-003.1 — Test cancellation compliance (2026-12-14)

Windows build and test commands on I-003 restored successfully and compiled Domain, Application and Host. The test project reported 20 xUnit1051 diagnostics; test execution did not start.

| Test file | Reported diagnostics | Corrected call sites |
|---|---:|---:|
| `ReactionCommandTests.cs` | 17 | 17 |
| `SpontaneousEventTests.cs` | 3 | 3 |

All affected calls now pass `TestContext.Current.CancellationToken` in accordance with [xUnit1051](https://xunit.net/xunit.analyzers/rules/xUnit1051). No suppressions, assertion changes or package changes. Static comparison confirms that removing the added token arguments restores both original test files exactly. The declared test inventory remains 59 cases.

| Verification | Result |
|---|---|
| Call-site coverage and unchanged test assertions | Passed (static comparison). |
| `git diff --check` | Passed. |
| `dotnet build Companion.slnx -c Release` | Developer reports success after applying the fix; exact output not recorded. |
| `dotnet test Companion.slnx -c Release --no-build --no-restore` | Developer reports the fix worked; exact test totals not recorded. |
| `scripts/smoke-i003.ps1` | Pending verification. |

I-003 smoke and exact test output remain outstanding. I-004 proceeds on the developer-reported build-fix success; both smoke scripts must be run before the v0.1 gate. Production route isolation remains a v0.1 acceptance check.

## I-003.2 — Documentation maintenance (2026-12-14)

The developer confirmed I-003.1 worked on the local machine. No additional build or test results were supplied. The upstream register and roadmap checkpoints are documentation-only changes; no runtime behavior or dependencies changed. I-003 smoke evidence and Production route isolation remain open.

## I-004 — Local dialogue (2026-12-14)

| Check | Result |
|---|---|
| Dialogue request schemas | Passed: 3 valid fixtures and 8 invalid sample objects. |
| Dialogue response schema | Passed: 4 valid outcome samples and 4 invalid sample objects. |
| Repository JSON parsing and staged whitespace check | Passed. |
| `dotnet build Companion.slnx -c Release` | Pending verification. |
| `dotnet test Companion.slnx -c Release --no-build --no-restore` | Pending verification. |
| `scripts/smoke-i003.ps1` and `scripts/smoke-i004.ps1` | Pending verification. |
| Production route isolation (`/api/chat` and simulation endpoints) | Pending verification. |

Declared suite: 104 cases (59 existing + 45 new). New cases: 18 domain language/profile, 17 application dialog and provider-policy, 10 HTTP contract/validator cases. Cancellable test calls use the active xUnit token or a linked token. Schema samples validate contract documents, not live HTTP output. The language marker cases are functional fixtures, not a measured language identification benchmark. The current provider is fake and does not issue audio, device commands or external requests.

Run both smoke scripts in order against a fresh Development host with default personality settings; verify the exact test summary before I-005. For the Production check, use a separate Production launch as described above; `/health` should return 200 and `/api/chat` should return 404 on POST with a valid body.

## I-005.1 — Studio foundation and backend smoke evidence (2026-12-14)

Developer supplied complete output for `scripts/smoke-i003.ps1` and `scripts/smoke-i004.ps1`: 12/12 checks passed in each script. This supersedes earlier pending smoke entries. Confirmed: health, guest defaults, touch/blush, TTL/correlation ID, deduplication, mute, stop and resume; UK/PL/EN routing, ambiguous text continuity, client isolation, explicit/tutor precedence, input validation and dialogue suppression. Exact xUnit totals and Production route isolation remain pending.

| Check | Result |
|---|---|
| `npm test` (Node 22.16.0) | 8 passed, 0 failed. |
| Standalone strict TypeScript check of face model, state contract and locale catalogs (tsc 5.8.3) | Passed. |
| TS/TSX syntax transpilation (12 files) | Passed, 0 diagnostics. Not a complete React type check. |
| `npm install` and `package-lock.json` | Pending. Generate the lockfile during initial setup and commit it. |
| `npm run lint` | Pending. |
| `npm run typecheck` / `npm run build` | Pending. |
| Browser and accessibility acceptance | Pending. |
| Web CI (`npm ci`, lint, tests, build) | Pending lockfile and repository run. |

Pure tests cover all eight expression geometries, random timing and gaze boundaries, color validation, locale catalog parity and positive/negative host state validation. They do not execute React effects or render a browser. Manual acceptance: open Studio with the host stopped, verify lab and offline indicator; start host, verify state and reconnect; test expressions, pet timeout, colors, pixel accents, motion toggle, reduced motion, keyboard and EN/PL/UK. No physical device or live write actions in scope.

## I-005.2 — Expressive Face (2026-12-14)

I-005.1 developer evidence: `npm.cmd install` completed with 171 packages added and zero reported vulnerabilities at that time; `npm.cmd run lint` passed, `npm.cmd test` passed 8/8, `npm.cmd run build` passed and Vite served the Studio. The browser screenshot showed the Sad pose and Ukrainian interface. Node 26.15.0 / npm 10.4.0 produced an EBADENGINE warning; ESLint 9.39.5 produced a deprecation warning. The supported Node range and CI baseline remain unchanged. The `/api/state` proxy refused connections while the backend was not running. Lockfile commit and dependency support review remain open.

| Check | Result |
|---|---|
| `npm test` (Node 22.16.0) | 17 passed, 0 failed. |
| Standalone strict TypeScript check of model, renderer, animation, polling and locale catalogs (tsc 5.8.3) | Passed. |
| Isolated Chromium renderer smoke | 12 animated/static frame comparisons passed across both skins; no page errors. |
| Full frontend lint / typecheck / Vite build | Pending verification. |
| React interaction, accessibility and host reconnect | Pending verification. |

Nine new pure tests cover contour compatibility, fixed dot grid, all pairwise blends, interrupted transitions, blink and gaze envelopes, seeded idle bounds, static/sleep policy, repeated affection and retry backoff. The isolated browser check exercises the actual transpiled Canvas renderer without the React wrapper. Full application acceptance remains separate; no device claims. Run `npm.cmd run lint`, `npm.cmd test`, `npm.cmd run build` and review `FACE-DESIGN.md` in the browser before committing the increment.

## I-005.3 — Speech preview and face refinement

| Check | Result |
|---|---|
| `node --experimental-strip-types --test` (Node 22.16.0) | 23/23 passed, including six new speech and tear cases. |
| `tsc --noEmit --strict --noUncheckedIndexedAccess --noUnusedLocals --noUnusedParameters --allowImportingTsExtensions --target es2022 --module esnext --moduleResolution bundler src/features/face/{speechModel,tearAnimation,faceRenderer}.ts` (TypeScript 5.8.3) | Passed for renderer and pure models. |
| TS/TSX parser | Zero syntax diagnostics in changed face/UI/catalog modules. |
| Isolated Chromium renderer + Web Audio | Six frame cases; open centers checked; both EN and PL samples decoded and played in separate 2.5-second windows; 151 frames each, normalized envelopes 0–0.758 and 0–0.885; no page errors. Isolated renderer pass; full React lifecycle and final visual review remain pending. |
| Full Studio lint/typecheck/Vite build and browser acceptance | Pending developer verification. |
| I-005.2 acceptance | Developer reported positive visual review and preference for Dot Matrix; full lint/build/test logs not supplied. |

Use the existing lockfile. Run `npm.cmd run lint`, `npm.cmd test`, `npm.cmd run build` and `npm.cmd run dev` in `src/Companion.Web`. In each style, choose Happy, play the EN and PL samples, switch expression and color during speech, test Stop and Reset, wait for natural completion and hide/reopen the tab. Inspect the Sad tear cycle. Verify reduced motion, motion-off and offline host status. Check no audio autoplays. No firmware or real voice gate is claimed.

## I-005.3.1 — Articulation and optical tear polish

Developer accepted the direction of I-005.3 and the impact animation, with reservations about mouth repetition, tear appearance and placeholder voice quality. Full I-005.3 build/test logs were not supplied.

| Check | Result |
|---|---|
| `node --experimental-strip-types --test` (Node 22.16.0) | 27 passed, 0 failed. |
| `tsc --noEmit --strict --noUncheckedIndexedAccess --noUnusedLocals --noUnusedParameters --allowImportingTsExtensions --target es2022 --module esnext --moduleResolution bundler src/features/face/{speechModel,tearAnimation,faceRenderer}.ts` (TypeScript 5.8.3) | Passed. |
| Full Studio lint/typecheck/build and visual acceptance | Pending. |
| New neural voice auditions | Not started; shortlist documented in VOICE-EVALUATION.md. |

Four additional cases cover equal-energy waveform variation, smoothed random offsets and silence reset, varied hollow contours with matrix dots, and tear detachment/stretch. Run the existing npm checks; compare both speech styles at normal playback speed and review a full tear cycle. No new packages, models or voice assets. Next implementation: I-005.4.

## I-005.4 — Live host integration

Developer review after I-005.3.1 still identifies repetitive oval/tilt speech. FACE-001 remains open for timed mouth cues at AC-024; this increment does not change the speech geometry or voice fixtures.

| Check | Result |
|---|---|
| `npm test` (Node 22.16.0) | 38 passed, 0 failed (27 previous + 11 live integration tests). |
| Standalone strict TypeScript check of live session, policy, contracts and HTTP client (TypeScript 5.8.3) | Passed. |
| Isolated strict TS/TSX check of App and imported modules with minimal React/JSX type declarations | Passed. Full React/Vite typecheck with installed dependencies remains pending. |
| `dotnet build Companion.slnx -c Release` | Pending verification. |
| `dotnet test Companion.slnx -c Release --no-build --no-restore` | Pending verification; 115 expected (104 previous + 11 origin-policy cases). |
| `npm.cmd run lint` / `npm.cmd run build` | Pending verification. |
| `scripts/smoke-i0054.ps1` | Pending execution against fresh Development host and Studio proxy. |
| Full browser behavior and Production route isolation | Pending verification. |

New web cases cover event construction, v1 reply/command validation, TTL and revision/generation eligibility, mapping and mute policy, confirmation before rendering, stop preemption, failed-stop hold, view switches, stale polls, HTTP request serialization and mismatch rejection, conflict/error/no-retry handling. Tests use a fake transport or mocked fetch; they do not prove a running backend or React browser interaction. New origin-policy tests cover exact allowlist, Production rejection, nonloopback and missing remote addresses.

Manual acceptance: run Release build/test, then start the Development host and Vite. Run the proxy smoke script from the repository root and restart the host. Open Live Simulation; verify touch increases mood, decreases boredom, plays affection once and returns to idle within command TTL. Repeat quickly to observe cooldown suppression. Simulate login; mute permits visual greeting. Stop clears live output and disables noncontrol events. Unmute must not resume a stopped host. Resume permits new events without replay. Idle check may intentionally produce no command; after at least one minute of inactivity and with mute disabled it becomes eligible under the existing policy. Verify local lab remains available offline, preview audio stops on leaving, no old event plays on returning, both styles and three locales work, and keyboard/reduced motion remain usable. Stop/restart the host to check offline backoff and recovery. Confirm Production routes remain unavailable. No hardware evidence is claimed.

### I-005.4 developer acceptance — 2026-12-14

`powershell -NoProfile -File .\scripts\smoke-i0054.ps1`: 15/15 PASS after restarting the host. Verified initial state via proxy, correlation/response IDs, allowed Studio origin, touch, mute, visual greeting, stop invalidation, suppressed stopped events, resume generation and forbidden unknown origin.

Developer reported the manual UI checks passed, except uncertainty about idle behavior: the receipt showed `simulation.idle_check` / `Suppressed`; no positive idle animation was reported. This is compatible with the policy, but the specific suppression reason cannot be established from the receipt. A positive idle animation remains unobserved in the supplied manual evidence.

Current policy: a prior interaction is required; minimum inactivity 60 s; minimum interval between eligible checks 30 s; spontaneous reaction cooldown 15 min; mute/stop prevent evaluation. Eligible probability is `0.05 + 0.15 * Boredom / 100`. An eligible unsuccessful roll updates revision and last-check timestamp (`Applied`, no command); successful roll emits `LookAround`, mapped to `curious` by Studio. A blocked probe produces `Suppressed` with no command. Existing deterministic domain tests cover eligible success/no action and cooldown boundaries; execution of the current full xUnit suite is not recorded here.

Exact current Release build/xUnit, web lint/test/build and Production route isolation results remain pending evidence. No hardware verification. BEH-001 and BEH-002 are recorded in ROADMAP.md.

## I-005.5 — Dialogue and personality UI

Developer subsequently observed `simulation.idle_check` / `Applied` with no visible expression change and confirmed the I-005.4 commit. The policy increments revision on an eligible unsuccessful roll; absence of a command is valid. The receipt alone does not establish whether a command was emitted. No positive live idle animation has been confirmed; retain BEH-002.

| Check | Result |
|---|---|
| `npm test` (Node 22.16.0) | 49 passed, 0 failed (38 previous + 11 dialogue cases). |
| Standalone strict TypeScript check of dialogue contracts, session, API and locale catalogs (tsc 5.8.3) | Passed. |
| Isolated App/imported module typecheck with minimal React/JSX declarations | Passed; not a full React dependency check. |
| Release build, xUnit, full frontend lint/typecheck/Vite build | Pending verification. |
| `scripts/smoke-i0055.ps1` and manual browser checks | Pending verification. |

Manual acceptance: start Development host and Studio. In Live, scroll to Conversation; verify actual profile values. Send Ukrainian, Polish and English greetings; send OK after English; check previous locale. Select Polish override and Ukrainian tutor concurrently; explicit wins. Select Auto with Ukrainian tutor; tutor wins and neutral reply. Disable humor; confirm neutral metadata. Clear session and verify locale resets. Verify mute/stop block sending, resume/unmute restores availability, switching to Lab clears transcript, cancellation/hidden tabs do not show late responses, offline recovery and all three UI locales work. Check keyboard navigation and narrow layout. No real voice, memory or face command is produced by chat.


### I-005.5 developer acceptance — 2026-12-14

All nine manual scenarios passed: language detection, continuity, explicit override, tutor, humor, personality, output policy, session reset and offline recovery. Clear Session remains available when the backend is offline; it only clears browser-owned data and does not issue a host request. Exact current Release/xUnit, web lint/build and I-005.5 proxy smoke logs are not yet recorded.

## I-005.6 — Quality and integration

| Check | Result |
|---|---|
| `npm test` (Node 22.16.0) | 50 passed, 0 failed. New live-session scenario checks suppressed, quiet, accepted and stale idle commands plus non-idle receipt reset. |
| `tsc --noEmit --strict --noUncheckedIndexedAccess --noUnusedLocals --noUnusedParameters --allowImportingTsExtensions --target es2022 --module esnext --moduleResolution bundler src/features/host/{idleDiagnostic,liveSession}.ts` | Passed (standalone modules). |
| `python -m py_compile scripts/verify-i0056.py` | Passed. |
| Runner helper smoke (local Python HTTP server) | Passed: startup, HTTP 200/404, busy-port rejection and owned-process cleanup. |
| Standalone Chromium native-role locator checks | Passed for meter and exact pet button. Not an application browser run. |
| TypeScript parser | All 28 Studio TS/TSX modules parsed without diagnostics. |
| `dotnet build Companion.slnx -c Release` / `dotnet test Companion.slnx -c Release --no-build --no-restore` | Pending; 117 declared cases expected. |
| Full Studio lint/typecheck/build, dependency audit and lockfile review | Pending. |
| `python scripts/verify-i0056.py` / Integration CI | Pending actual application execution. |

New deterministic xUnit theory covers both eligible roll outcomes and suppression with injected clock/random. No behavior probability or timing changes. Browser runner starts a fresh Release host in Development with the built Studio preview, exercises UI and offline recovery, then starts Production and verifies health, absent simulation/chat/personality routes and forbidden Studio origins. The script owns and stops only the processes it starts; no hardware or network service credentials are required. The Playwright pin is test-only. Review logs and screenshots under `artifacts/i0056/`. The browser runner is not evidence of a passing run until it completes successfully. The limited focus, language and viewport checks are not a WCAG conformance audit. See QUALITY-GATE.md.

Repository review identified the broad `*.wav` ignore rule excluding the two synthetic preview fixtures on a clean clone. Explicit path exceptions were added; other WAV recordings remain ignored. Stage and verify both fixtures and the existing npm lockfile before pushing. The runner exercises playback and explicit stop for both fixtures.


### I-005.6.1 — Windows verification and browser diagnostics

Developer results (2026-12-14): Release build passed (3.8 s); xUnit passed 117/117, zero failures or skips. Python 3.12 environment, Playwright 1.57.0 and Chromium installed successfully. The actual browser runner passed the initial connection/personality scenario, then failed the idle diagnostic text assertion. No subsequent browser or Production scenarios were verified by this run.

The I-005.6 source renders the expected diagnostic for a suppressed idle response. The runner serves `dist` via Vite preview, not current TypeScript sources. A stale Studio build is a plausible cause, not a confirmed diagnosis. The next run must use a fresh web build. The runner now checks the I-005.6 screen marker, asserts the correlated HTTP response and suppression without a command, then checks the specific receipt. It prints the event ID, outcome and command presence, plus the receipt on failure. No application behavior or probability changed.

Rebuild Studio (`npm.cmd run build`), stop local app processes and rerun `scripts/verify-i0056.py`. Review `artifacts/i0056/failure.png`, `development.log`, `studio.log` and the console if any check fails. Browser and Production isolation remain pending.

Patch checks: Python syntax compilation passed; 50/50 web logic tests passed on Node 22.16.0; the new build-marker and receipt assertions passed in isolated Chromium with a stubbed response object. Full HTTP/browser integration remains pending.


## I-006 — Local quality evidence and release review (2026-12-14)

| Check | Result |
|---|---|
| `dotnet build Companion.slnx -c Release` | Passed on Windows (3.8 s). |
| `dotnet test Companion.slnx -c Release --no-build --no-restore` | 117 passed, 0 failed, 0 skipped. |
| `npm.cmd run lint` | Passed. |
| `npm.cmd test` | 50 passed, 0 failed, 0 skipped. |
| `npm.cmd run build` | Typecheck and Vite 8.4.3 production build passed; both synthetic WAV assets emitted. |
| `python scripts/verify-i0056.py` | Passed on Windows with Python 3.12 and Playwright 1.57.0: 25 PASS lines and successful completion. |

Browser coverage includes actual profile, correlated suppressed idle probe (HTTP 200, no command), touch and expiry, three-language dialogue, output policy, Polish/Ukrainian/English 320 px layouts, reduced motion, both audio fixtures, keyboard activation, local lab isolation, session reset, offline clearing and reconnect. Browser page errors: none. Production health passed; all four Development endpoints were unavailable and requests with Studio origin were rejected. The developer stopped the existing backend to resolve the runner's busy-port guard. The original idle assertion failure did not recur after a fresh web build and diagnostics update; its root cause is not confirmed.

Remaining evidence: supported Node 24 clean install and current audit, tracked lockfile and fixtures, I-005.5 dedicated proxy smoke, remaining manual accessibility/presentation review, and all three CI workflows on the candidate commit. The supplied logs do not establish these results. No physical device or real TTS/LLM verification is claimed. Release tag pending.
