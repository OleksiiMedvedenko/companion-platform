# H2.12c — exact H29 recovery preflight

**Read-only, no flash writes or automatic reset.** H29 is accepted VALID; H212 is only a reviewed candidate. Do not run any historical H29 install/retry/accept/restore commands for H212.

1. With H29 running, optional fresh smoke: Arm, Greet, short LCD tap/release, Stop; all 12 expression controls stay disabled. Stop combined Host/Studio with Ctrl+C; close other serial monitors. Keep USB connected.
2. Run offline plan from repository root:

```powershell
py -3.12 -B firmware/tools/Prepare-H212-ReadOnly.py --plan
```

This checks local H27/H1 recovery manifest and full backup, prior H29 install/staged/accept markers, exactly one historical H29 accepted full `valid.bin`, pinned old app hash and exact reconstructed VALID image, then the new reviewed H212 app/report. No USB or writes.

3. Only after offline PASS, run the read-only capture:

```powershell
py -3.12 -B firmware/tools/Prepare-H212-ReadOnly.py --snapshot --port COM3
```

Type `READ H29 RECOVERY` if ready. USB enters the ROM loader; current app stops. No reset at end. Pinned esptool 5.7.0 checks board MAC, security and 16 MB quad flash. Keep the device connected. The complete live image must equal the previous accepted H29 VALID readback; protected bytes are not ignored. The capture takes approximately 75 seconds. No writes, no retry, no erase, no reset.

4. Send only `H212-preflight.txt` from KoKo-Temp. Private raw recovery copies and manifest remain under KoKoBackup/H212-before-* and outside Git. Do not send full flash data or credentials. Leave ROM loader connected while review is pending. If any step fails, stop and send the console output. Historical H1 and original H29 backups remain unchanged.

Future write scope (NOT approved by this package): exact app extent `[0x510000,0x62e000)` and second metadata sector `[0xe000,0xf000)`. Both H29 and H212 use OTA1. Returning to H29 requires restoration of the verified saved app extent and second metadata, not reliance on automatic rollback. Factory OTA0 and every other byte remain outside scoped writes. Later installation must compare the live image again, verify app/metadata readbacks and full expected staged image, boot PENDING once and verify actual expression outputs, Stop, fresh reconnect, and exact final acceptance evidence before marking VALID.
