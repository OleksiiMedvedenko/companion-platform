# H2.12d — pinned trial and separate acceptance

Preflight actual PASS. Current H29 recovery is the exact public receipt pinned in Deploy-H212-Expressions.py, private copies under KoKoBackup/H212-before-5v1xggz7. Keep H1 and H29 backups and all candidate artifacts. No router/firewall/TLS changes. The ZIP only syncs source and runs mocked tests/offline plan.

From repository root, with USB connected, all serial monitors closed, and Host/Studio stopped:

```powershell
py -3.12 -B firmware/tools/Deploy-H212-Expressions.py --install --port COM3
```

Type INSTALL H212 TRIAL only if approved. Recheck all live 16 MiB, verify app range and NEW metadata, full readback before boot. No retry. Keep powered; once PENDING boots, ten-minute device review limit applies. Immediately start Host/Studio with explicit H212 cold-boot pairing:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-Companion.ps1 -AiProvider fake -Connect -Firmware H212 -Port COM3
```

Wait for telemetry prompt then hold LCD two seconds and fully release. Existing private DPAPI profile; never type or share secrets. In another PowerShell from repo:

```powershell
py -3.12 -B firmware/tools/Deploy-H212-Expressions.py --exercise --port COM3
```

Follow prompts. Restart Host/Studio WITHOUT -Connect when asked; new disarmed session. Watch physical robot; confirm each of twelve poses only if visibly correct. Each command is exact session-bound and correlated ACK; next pose waits for display slot. Then two separately admitted LCD reactions, Host Stop and physical neutral, local two-second hold/release only when prompted. On PASS send result immediately, leave powered and USB connected. No writes in exercise. Do not use Studio buttons during scripted review. Do not reset PENDING. Any failure: stop and report; no automated retry.

Separate authorization after successful review: --accept checks matching review receipt and fresh PENDING READY telemetry, compares exact all 16 MiB and writes only second metadata sector VALID; full comparison before boot. --monitor verifies fresh VALID samples. If review timeout/failure, explicit --restore restores exact H29 bytes only in same reviewed app/metadata ranges after protected comparison, verifies all flash before boot. No automatic restore or acceptance. Exact image evidence does not prove universal runtime flash isolation. All artifacts/receipts private except compact hash report.


## H2.12e completed-review finalization (single observed trial)

The 600 s *runtime* gate remains. The full physical review completed at 580072 ms (READY), then the original acceptance command timed out before reading/writing flash. Owner subsequently observed the same PENDING/STOPPED trial with WAIT at 724871 and 726875 ms. Because STOPPED is absorbing for this lifecycle, the already-completed physical evidence can be separately adjudicated rather than repeated, provided the exact pinned local receipt, later telemetry with unchanged radio/transport counters and both entire image comparisons match. Uptime/counters and exact PENDING image support continuity; they do not independently prove a unique hardware boot identifier. This is a deliberate case-specific PC acceptance timing change, not a relaxation of the runtime safety limit. Original --accept continues to require fresh READY.

```powershell
py -3.12 -B firmware/tools/Finalize-H212-Completed.py --plan
py -3.12 -B firmware/tools/Finalize-H212-Completed.py --accept-completed --port COM3
```

Typed `ACCEPT COMPLETED H212 REVIEW` authorizes only this specific reviewed late finalization. Only second 4 KiB metadata may be written. If telemetry/receipt/identity/full flash deviates, STOP. No automatic retry. On PASS run the original --monitor before pairing again.
