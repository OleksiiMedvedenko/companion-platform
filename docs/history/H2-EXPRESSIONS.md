# H2.12 physical expression audition

Owner requested explicit manual testing of all 12 Studio expressions on the physical Companion. This is separate from semantic greeting (30 s cooldown) and LCD touch behavior (2 s shared cooldown).

## H2.12a — candidate firmware and contract only

- Poses: neutral, happy, affection, sad, angry, sleepy, surprised, curious, shy, wink, skeptical, thinking.
- Use the existing original Dot Matrix geometry; no assets or code imported.
- [ADR-0021](../adr/0021-physical-expression-audition.md) and [extension wire](../../contracts/device/v1-expressions/WIRE.md) define the guarded preview mechanism.
- H2.9 firmware stays installed. Legacy Host/Studio continues to work normally, including H2.11 LCD reaction and Stop. Do not use prior H29 deployment tools on H212.

Windows from repository root:

```powershell
py -3.12 -B scripts/verify-h212-contract.py
py -3.12 -B firmware/tools/Build-KoKoH2-LinkReview.py --expressions
```

These commands do not open USB or write flash. Candidate compile retains local `H212-expressions-app.bin`, `H212-expressions-review.txt`, and `H212-expressions-evidence.zip` in KoKo-Temp. Send the review text only initially; the app/evidence stay local unless separately requested for hash/link inspection. H29 artifact names remain unchanged.

## H2.12b — dual-revision Host and physical Studio

H2.12a Windows target build, exact app/ELF and wrappers reviewed (see [verification](../VERIFICATION.md)). H2.12b changes only Host/Studio, tests and docs. No new firmware compilation or upload. Existing H29 device negotiates the legacy hash and will still greet/react/Stop; all twelve audition buttons remain disabled. Only an authenticated H212 session with the exact extension hash enables physical audition.

- Use the existing combined launcher, without USB provisioning when the robot is already powered and provisioned.
- Physical Companion → Arm display → choose a pose. Real session-bound command; HTTP acceptance is not a render ACK. The last expression status is correlated to that exact command ID, correlation ID and generation. No semantic state or mood mutation.
- No greeting cooldown applies to explicit audition. Existing two-second display window/freshness, arm/Stop and single-slot admission remain. Wait until the next expression is enabled; no queued replay. Stop cancels outstanding audition and blocks new output until explicit arm; late ACK cannot revive a canceled expression.
- Old firmware retains previous greeting, LCD behavior and Stop. Expression lab stays local-only; simulation UI does not issue arbitrary device commands.

H2.12b Windows local gate (no USB or LAN listener):

```powershell
py -3.12 -B scripts/verify-h212-contract.py
dotnet test Companion.slnx -c Release
py -3.12 -B scripts/verify-h2-gateway.py
Push-Location src/Companion.Web
npm test
npm run lint
npm run build
Pop-Location
```

The schema verifier needs jsonschema 4.26.0 (install once using Python 3.12 if missing). The loopback probe covers both revisions; it does not execute ESP32 code. Windows schema, 162 .NET, 70 Node, lint/typecheck/Vite and real dual-revision WSS PASS after a test-only unused-variable fix. The connected H29 screenshot shows twelve disabled expression controls as expected.

## H2.12c — recovery checkpoint (read only)

The candidate uses exactly the same sector extent as H29, OTA1 `[0x510000,0x62e000)` and the second metadata sector `[0xe000,0xf000)`. OTA0 (factory) is not edited. Since H29 and H212 share OTA1, automatic rollback is not an H29 recovery guarantee: the saved exact H29 app/metadata must be available locally. Historical H1 recovery remains untouched. See [H212 preflight runbook](H212-PREFLIGHT.md).

The new tool verifies the original H1 snapshot against historical pinned hashes, the single historical H29 accepted full VALID readback and H29 app hash, then the exact H212 candidate app and report. The live read must equal all 16 MiB of the established H29 VALID image. No device write/erase/reset operation in this adapter. On success save verified full, app-extent and metadata recovery files plus a compact hash-only receipt. Owner must explicitly initiate read-only capture after stopping Host/Studio; ROM loader remains active. Separate approval and separate write adapter required.

## Next

H212-preflight receipt reviewed; Windows verified all 16 MiB exactly match accepted H29, and saved verified recovery copies. H2.12d provides hash-pinned trial installation, physical review, acceptance and explicit H29 recovery, with separate typed authorization for each write. Follow [H212 deployment](H212-DEPLOYMENT.md). Do not use prior H29 tools. Physical acceptance must verify all twelve poses visibly, ACKs, touch/Stop, fresh reconnect, and exact readback. Audio, head sensors and motion remain separate gated hardware tasks.
