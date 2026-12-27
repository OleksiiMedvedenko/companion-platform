# Companion H2.9 Stable — accepted firmware and operating runbook

State: H29 permanently accepted in OTA1 (`VALID`), exact post-exercise PENDING and pre-reboot VALID full-flash comparisons PASS, fresh VALID reboot telemetry PASS. Authentic WSS, extended retry, physical display ACK, two LCD events and both Stop paths passed during the PENDING exercise. Full power removal, offline LCD observation after acceptance and extended soak remain open. No reinstallation or acceptance needed. See [ADR-0018](adr/0018-guarded-permanent-firmware.md), [H28 physical evidence](H2-PHYSICAL-EVIDENCE.md) and [STATUS](STATUS.md).

## Build and verification

Use the existing pinned Windows Arduino installation, no package upgrades or USB. From the monorepo root:

```powershell
py -3.12 -B firmware/tests/test_h29_image_plan.py
py -3.12 -B firmware/tools/Build-KoKoH2-LinkReview.py --stable
```

The build checks the existing SDK/archive fingerprints and partition hash, compiles four target test objects (not executed), then links the actual H29 candidate. It retains `H29-stable-app.bin`, `H29-stable-review.txt` and `H29-stable-evidence.zip` in sibling KoKo-Temp. Share only the compact report and requested review ELF/archive; raw flash backups and private pairing stay local. The app is not approved by the build. Do not use Arduino Upload or the archived H27/H28 deployment commands. Linux native regression is `python -B scripts/verify-h29-native.py` and is also wired into Firmware policy CI; no target or device access in that job.

## Reviewed H29 build (2026-12-19)

| Item | Reviewed value |
|---|---|
| App | 1,168,704 B; SHA256 `928a31d2a8927a1a4ab50b3d30a8e50d1e1a8c77898c7b26203fe8e9ccb8f32f` |
| ELF | SHA256 `196fd0864d0fb851a1e862823259900b0b283cd197a7d32be390648ce7eafb4d` |
| Report | SHA256 `e86c9e2c0a0e8927fe509eade47179672c5b30d2e7a59fcbd60f93452f892686` |
| Partition table | SHA256 `48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b` |
| Exact write ranges | OTA1 `[0x510000,0x62e000)`; second metadata sector `[0xe000,0xf000)` |

Windows compiled 4 Xtensa test objects (not executed), 1,168,551 sketch bytes and 99,408 static RAM bytes. Independent BIN checksum 0xbe and appended SHA256 passed; actual ELF hash matches image descriptor and Xtensa entry point 0x40375a60. All 26 deny wrapper functions retained, no corresponding real guarded API function symbols; low-level/isolation proof remains qualified. Source unchanged since build. The new deployment adapter pins the actual app/report and the previously validated full H1 recovery snapshot. Do not rebuild or substitute until the new hash is reviewed.

## Historical installation and physical acceptance (completed; do not rerun)

Start Host before the PENDING boot to preserve the ten-minute review budget. Use a separate PowerShell window; keep Studio closed for this test:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-CompanionHost.ps1 -AiProvider fake
```

The script uses the existing private gateway configuration, checks the bound IP remains local, and changes no firewall/router/VPN settings. Leave this terminal open; Ctrl+C stops it. From repository root in another PowerShell, with the reviewed device connected by USB and other serial monitors closed:

```powershell
py -3.12 -B firmware/tools/Deploy-H29-Stable.py --plan
py -3.12 -B firmware/tools/Deploy-H29-Stable.py --install --port COM3
```

`--plan` is offline. `--install` asks `INSTALL H29 TRIAL`, verifies identity/security and all 16 MiB against the exact saved H1 image, writes only the reviewed OTA1 extent, verifies it, writes NEW second metadata, compares all flash and boots once PENDING. Observe offline blink and a short physical tap/release. Do not reset or power off during PENDING. Start the existing volatile provisioning and live exercise:

```powershell
py -3.12 -B scripts/connect-companion.py --port COM3
py -3.12 -B firmware/tools/Deploy-H29-Stable.py --exercise --port COM3
```

For provision, hold LCD two seconds only after the prompt, then release. `connect-companion.py` uses existing private `device.json` and DPAPI `wifi.json`; no password entry. The exercise guides Host stop/restart until a retry count above the old four-attempt cap is observed, then checks a different disarmed/muted session, explicit arm, one greeting and applied ACK, owner physical confirmation, two new LCD events, Host Stop and physical neutral. Each tap must be 0.1–0.5 seconds, then lift completely; wait for `LCD TAP received` before the next tap. Holding for two seconds in running state stops the trial. Follow the prompts: only after `HOLD_STOP`, hold the LCD at least two seconds and release to stop radio. `review=READY` must be fresh PENDING, with zero guard denies, cleared epoch and successful radio teardown. Script saves a private review receipt outside Git. Exercise does not flash, confirm or reset; report its output before acceptance. No automatic greeting resend; on failure it requests Host Stop if arm may have succeeded. The retry counter is printed while Host is down; do not restart Host before `PASS stable retry count`.

After explicit acceptance approval, `--accept --port COM3` requires the completed receipt, matching install/staged journals, typed `ACCEPT H29 STABLE`, another fresh READY sample and exact full PENDING flash. It writes ONLY the second 4 KiB metadata sector to VALID, compares all flash and resets. `--monitor --port COM3` passively checks fresh VALID telemetry; no writes/reset. Verify actual power cycle, blinking/local tap and fresh network session afterwards. Do not run `--accept` after any reset/fallback or if review is incomplete. No automatic retry; if a write/readback fails, leave connected and report. `--restore --port COM3` asks `RESTORE H1 FROM H29`, checks all protected bytes and restores the exact reviewed H1 image/metadata; it works without H29 app or report. If protected bytes differ, stop without writes. Pending reset may select factory OTA0, not H1; accepted H29 does not intentionally roll back on reset. Never use archived deployment tools or a merged image.

## First PENDING trial and controlled reattempt (2026-12-19)

Owner reported exact H29 preboot staging PASS, private DPAPI provision accepted, authenticated initial and fresh disarmed sessions, attempts 4 → 8 with Host down, greeting ACK applied and visible change confirmed. LCD exercise did not receive two events; Host Stop unavailable. At uptime 390–394 s, `state=3 ota=PENDING net=STOPPED error=0 guard_denies=0 review=WAIT`; attempts=9, association/IP=1, WSS sessions=3, failures=6, stage OPEN, TLS flags zero. Local long hold is consistent with the earlier-than-deadline Stop but the actual input duration was not captured. The review was not eligible; no approval to accept. Do not reset the PENDING app ordinarily.

One additional trial was authorized and used, with the same pinned binary. `--retry --port COM3` requires matching install/staged journals, no review/acceptance/retry marker, explicit `RETRY H29 TRIAL`, and exact full PENDING or ABORTED candidate bytes. It writes ONLY second metadata sector `[0xe000,0xf000)` (NEW), compares all flash, and boots once. No automatic retry or application rewrite. It cannot run again; on failure stop and report. Start Host first; after retry, `connect-companion.py` and `--exercise` as above. The same complete physical review and separate acceptance approval are mandatory. The tool displays observed tap counts; if a session stops, the test fails without silently treating it as success.

## Successful retry and permanent acceptance (2026-12-19)

The metadata-only retry compared all 16 MiB against the exact existing candidate and restored NEW selection via the second sector only. After one LCD timing timeout, the next exercise succeeded without a flash operation: attempts 6 → 10 while Host stopped, new disarmed/muted session with null prior ACK, one greeting applied with owner-confirmed physical expression, LCD touch count 2, Host Stop disarmed/muted, owner-confirmed neutral face. `H29 state=2 ota=PENDING net=CONNECTED error=0 guard_denies=0 review=HOLD_STOP uptime_ms=290176 heap=154512 psram=8189932`; after deliberate hold/release, `state=3 ota=PENDING net=STOPPED review=READY uptime_ms=300349 heap=249988 psram=8229832`, same zero error/denies. Owner authorized `ACCEPT H29 STABLE`, fresh READY at 344543 ms. Full exact PENDING image readback passed, only second 4 KiB metadata written, hash verified, all 16 MiB compared to expected VALID image; protected storage unchanged. Reboot `--monitor` reported `state=0 ota=VALID net=IDLE error=0 guard_denies=0 review=WAIT` at 6040 and 8044 ms, heap 264208, PSRAM 8230096. `review=WAIT` is expected in VALID/locked lifecycle, not an acceptance failure.

## Normal VALID operation

No flash operation is necessary for daily use. Start the existing gateway and connect Companion by USB (from repository root, separate terminals):

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-CompanionHost.ps1 -AiProvider fake
py -3.12 -B scripts/connect-companion.py --port COM3
```

Follow the LCD two-second hold/release prompt. No password re-entry. Once connected, operate using the authenticated local gateway. This is still the display transport increment, not automatic voice/motion. With the robot VALID and idle, an ordinary power off/on is allowed; power removal is not required for provisioning. After each cold boot, expect offline animation then volatile provisioning again. `--monitor` is purely diagnostic. Do not execute `--install`, `--retry`, `--exercise` or `--accept` on this accepted firmware.



- Cold boot: neutral animated face, short LCD tap/release gives local happy pose, no Host required. Pair only when USB PC provisioner is open and LCD hold/release grants the window.
- Paired: neutral during reconnect; server commands still require fresh explicit arm; never replay prior output. Short LCD taps are diagnostic events; no autonomous networked reaction until Application routing is implemented. Host Stop retains session disarmed. Local long hold stops network and clears output until reboot.
- Trust freshness expires after eight hours. No device-side credential persistence or automatic boot-time Wi-Fi/time provisioning yet. Reboot VALID and run the same PC command again; the encrypted PC Wi-Fi profile avoids manually typing secrets. Power off normally only after VALID and idle/no flash operation. In pending trial do not reset before evidence review.

Exact PENDING readback and permanent acceptance completed; full power-cycle behavior, post-accept offline LCD observation, fresh VALID network session and extended soak remain open. No voice, head motion, camera, top sensor or autonomous cold-boot LAN connection shipped in H29. H2.10 adds separate host-side [physical Studio controls](H2-STUDIO.md) without a firmware change; actual connected UI, display ACK, eight LCD events and Stop state were observed.
