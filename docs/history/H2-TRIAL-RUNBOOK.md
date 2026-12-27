# Archived H2.1–H2.8 runbook

Historical procedures only. H28 trial and one retry completed and H1 restored. Do not execute these hardware commands, even if they remain available in source. See [current runbook](../WINDOWS-RUNBOOK.md).

### H2.1a offline check

From the monorepo root run `py -3.12 -B scripts/verify-h2-host.py`. Requires the existing .NET SDK selected by global.json. Builds in a temporary directory under sibling KoKo-Temp and runs only the console probe. No USB, COM port, web server, credential or firmware operation. Expected output includes `PASS host candidate (10 assertions); serialized fixture equal`. Also run `node --experimental-strip-types scripts/verify-h2-studio.mjs` and `node scripts/verify-h2-lifecycle.mjs`. Actual hardware remains on H1.2 RC. Do not start a LAN listener or reflash.

### H2.1b candidate check

From the monorepo root run `py -3.12 -B scripts/verify-h2-session-host.py` (revision verification and new .NET console probe, expected `PASS inbound codec and ordering`). Then `py -3.12 -B firmware/tools/Inspect-KoKoH2-Sdk.py` (read-only SDK API/config inventory; default ArduinoCLI is sibling of Assistant_Koko). The source-update package runs both. No need to connect USB, start Studio/Host, install a package or update the SDK. No secrets/recordings are inspected. Keep the approved H1.2 RC on Companion. The next step is protocol freeze and controlled transport implementation after trust/SDK review.

### H2.2 real gateway loopback probe

Run `py -3.12 -B scripts/verify-h2-gateway.py` in the monorepo. The source update also runs the improved `py -3.12 -B firmware/tools/Inspect-KoKoH2-Sdk.py`. The probe starts/stops a short-lived real .NET Kestrel app on two dynamically chosen loopback ports, temporary in-memory test credentials/CA; no port 5080/5081 conflict intended, no existing processes killed, no OS trust change or firewall rule. It does not start the installed device, require USB or touch any real Wi-Fi credentials. Pass output ends in `PASS H2.2 loopback gateway probe`. Do not set `COMPANION_DEVICE_GATEWAY_CONFIG` or expose LAN yet; normal Host starts unchanged. Future config must live outside Git and contain device UUID, two different token SHA-256 hex digests, private PFX path/password; creation/protection and physical provisioning are separately reviewed.

### H2.3 native codec and static radio review

In the monorepo run `py -3.12 -B firmware/tools/Review-KoKoH2-Radio.py` (the source update runs it). Uses installed pinned Xtensa compiler only to compile a portable `.o` in a disposable local workspace, not Arduino upload/firmware, then inventories selected DIO/QSPI SDK archives and relocations. Result `H23-radio-static-review.txt` under sibling KoKo-Temp contains only SDK/symbol evidence; send this text report and console summary. No USB/flash/NVS/Wi-Fi/config changes. Do not flash or change SDK flags in place. A failed/missing symbol review is not permission to bypass guards. Keep current H1.2 RC installed.

## H2.4 | Full-link review (compile only)

Run `py -3.12 -B firmware/tools/Build-KoKoH2-LinkReview.py` from the monorepo (automatically invoked by the H2.4 update ZIP). Uses the existing exact 4.0.0 core/0.3.1 M5GFX and known SDK archive hashes. If needed, creates a temporary SUBST drive for path quoting and removes only its own mapping; reuses an existing exact mapping without removing it. Builds disposable source under sibling KoKo-Temp; installed H1 source and flash remain unchanged. Output `H24-link-review.txt`, `H24-link-evidence.zip` (ELF/map/report only). Send the text report and console summary. No USB required. Do not upload, flash, run the linked radio, or edit the SDK. No network provisioning or LAN services changed. If link fails, send error output; do not install new core or loosen guards.

## H2.5 full transport link review

Run the H2.5 source ZIP once, as previously. Same existing toolchain; temporary mapping reused/removed as before. Output H25-link-review.txt and H25-link-evidence.zip. The H1.2 RC remains installed, no USB access, no radio invocation, no flash. Do not change SDK or weaken certificate validation if build fails. Report terminal output and compact link report.

## H2.6 integrated compile review and gateway regression

Run the H2.6 ZIP once. It compiles the separate link-only H2.6 review sketch, retains H26-link-review.txt and H26-link-evidence.zip, and executes the real .NET ephemeral loopback gateway probe (new address validation, existing route isolation/auth/Stop/ACK). No USB or LAN opened, no installation of packages, no flash. Do not deploy the ELF.

Private identity preparation is available but NOT invoked automatically. After the owner selects the PC's actual RFC1918 interface, `py -3.12 -B scripts/prepare-h2-gateway.py --address <PC_PRIVATE_IP> --out "$env:USERPROFILE\KoKoBackup\H2-private"` can create files in a **new** private directory, if the existing optional cryptography package is available. Verify inherited Windows ACL; never share files. It does not open a port or request Wi-Fi credentials. Do not set COMPANION_DEVICE_GATEWAY_CONFIG or start the private listener until the physical trial and firewall scope are reviewed. Keep :5080 and :11434 local.

## H2.7 trial preparation (no flash writes)

Close all serial monitors. Keep Companion connected by USB; ensure COM3 is the known device. Place the executable source archive in the sibling KoKo-Temp folder and run:

```powershell
py -3.12 -B "D:\Olek\my projects\Assistant_Koko\KoKo-Temp\KoKo-H27.zip"
```

The updater backs up source, builds the separate trial with pinned SDK and checks the ELF/map. It then reads the live 16 MiB flash, taking approximately 75 s, and compares protected regions to the reviewed pre-H1 snapshot. It leaves the board in the download loader with no reset; a blank display is expected. No flash writes, erases, security changes or gateway startup. On any failure stop, report the error and do not run a flash command. Return only H27-trial-review.txt and H27-preflight.txt from KoKo-Temp. Keep the candidate .bin, raw flash and private recovery folder local. The owner must explicitly approve a separate installation and H1 restoration procedure after review. Do not use Arduino upload/merged images.

### H2.7 scoped trial deployment (separate owner approval required)

The build and read-only capture are complete. Do not rebuild H27 or substitute a new app: the deployment tool pins actual uploaded app, ELF, H1 and recovery hashes. Source-only deployment patch adds the owner-local script and synthetic tests. Use `--plan` for offline file/extent checks, never writes. Before `--install`, select one actual private IPv4 LAN interface and have the local Host gateway ready. A PC can use Ethernet or 5 GHz while the device uses 2.4 GHz on the same permitted LAN. Do not allow Public firewall access, open ports 5080/11434 to LAN, or weaken TLS. If firewall blocks 5081, a separately approved private-profile rule should be limited to the exact local IP and relevant local subnet, then removed after the trial. No firewall changes are automatic.

Explicit install and restore must be approved and confirmed separately:
- `py -3.12 -B firmware/tools/Deploy-H27-Trial.py --plan` verifies local files, no USB.
- `py -3.12 -B firmware/tools/Deploy-H27-Trial.py --install --port COM3` prompts INSTALL H27 TRIAL. Recheck full live flash against pinned H1, write exact [0x510000,0x62d000) app sectors, verify, then [0xe000,0xf000) NEW metadata, full readback before reset. If not exact, stop and leave loader active. Never run again once attempt journal exists.
- With separate consent, `py -3.12 -B firmware/tools/Deploy-H27-Trial.py --restore --port COM3` prompts RESTORE H1.2 RC. Read full post-trial state, refuse writing on protected-region change, restore exact app sectors and metadata, compare whole flash to saved H1 before reset. The trial-attempt journal authorizes the recovery range but not owner consent. Confirm H1.2 RC serial and display after recovery.
- Local operator script `scripts/h27-gateway-operator.py --config <local operator.json> status|arm|greet|stop` uses only loopback :5080; token never passed in command line. 202 is admission, not applied ACK. Never send tokens or raw backups to chat.

The H27 trial does not mark its app VALID. On unexpected reset, factory OTA0 can be selected. Restoration of H1 must be explicitly performed and verified; it is not equivalent to fallback. Independent voice/motion stages await H2 acceptance.

### H2.7 Public profile and one paced retry

Owner selected the Public Windows profile instead of applying the broader Private profile. Actual rule KoKo-Gateway-5081 is limited to Companion.Host.exe, Wi-Fi interface, TCP 5081, local 192.168.1.45, remote 192.168.1.0/24 and edge traversal blocked. Do not enable broad app access, change router/VPN settings or expose 5080/11434. Retain the rule disabled when the trial/Companion is not in use; verify the home SSID and local IP before enabling it again. A future stable pairing and exact device address rule will be reviewed separately.

First H27 app boot passed, but USB provision was refused before radio startup. Apply the PC-only paced retry patch; do not rebuild or upload app. With separate owner consent, `py -3.12 -B firmware/tools/Deploy-H27-Trial.py --retry --port COM3` prompts RETRY H27 TRIAL. It requires the original attempt journal, exact same H27 app and entire flash except the reviewed PENDING/ABORTED trial metadata, writes only second otadata sector back to NEW, compares 16 MiB before one boot. A retry marker prevents a second retry. After boot, run the existing `provision-h2-trial.py --send` with local pairing profile; the sender now paces 32-byte frames. Use the actual 2.4 GHz network name first, then its password (hidden). If refused again, do not reset or retry; collect passive status and restore H1. No physical network acceptance inferred.

### H2.8 diagnostic build only

H27 authorized single retry succeeded at pacing but did not connect. Restore H1 via the existing `Deploy-H27-Trial.py --restore` before considering another deployment. Keep the existing gateway and pairing; no router or VPN changes. The Public scoped rule may be reused while on the same home network, but disable it when not using Companion. Prepare H28 with its source ZIP; it compiles and retains H28-trial-app.bin, H28-trial-review.txt and H28-trial-evidence.zip separately, no USB or flash writes. Do not substitute H28 into the H27 pinned deployment utility. Send only review report and artifact evidence requested for separate deployment review. Once approved/booted, provision using existing profile with `--revision H28`. Telemetry lines H28 state, H28 radio, H28 wss contain failure stage/code and counters; never share private pairing files or raw flash.

### H2.8 | Local firewall conflict and single trial

Keep the existing Public profile and the exact gateway allow rule. If recurrence: use `pktmon` filtered to phone IP and TCP 5081 to confirm inbound SYN and capture all components for drop reason; use `netsh wfp show netevents file=- protocol=6 localaddr=<gateway-ip> remoteaddr=<phone-ip> localport=5081` (no timewindow; it returned FWP_E_INVALID_INTERVAL on this PC). Determine the `filterOrigin` and exact application; only a verified local auto-generated block for this specific Host may be disabled with owner consent. Do not blanket-disable query user rules, security products, notifications or firewall. In the observed case the specific TCP Query User GUID was 9EAED95E-EF08-4E52-B24F-97BCB2533173; the runtime filter ID is not a stable identifier. Keeping the Public scoped allow exception is deliberate and supersedes the earlier Private-profile-only proposal. Direct IP HTTP 400 is expected with the hostname filter; do not bypass certificate checks or broaden AllowedHosts.

The new executable source ZIP runs synthetic H28/H27/pacing tests and `Deploy-H28-Trial.py --plan` only. It does not open USB or write flash. It reads local recovery and exact build hashes. Do not rebuild after review. Owner approval is separate for physical installation and restoration. Keep Host running with the same private gateway pairing and fake provider. Close other COM3 monitors.

- After approval, `py -3.12 -B firmware/tools/Deploy-H28-Trial.py --install --port COM3`; confirmation `INSTALL H28 TRIAL`. Verifies identity/security/geometry, exact live H1 16 MiB baseline, writes only aligned OTA1 [0x510000,0x62e000) and second metadata [0xe000,0xf000), verifies entire flash before the single trial boot. No retry authorization.
- Immediately after boot use `py -3.12 -B scripts/provision-h2-trial.py --revision H28 --send --config "$env:USERPROFILE\KoKoBackup\H27-private\device.json" --port COM3`; input actual 2.4 GHz SSID and hidden password, hold physical LCD 2 s and release when prompted. Observe redacted H28 telemetry; never send credentials.
- Local operator status/arm/greet/stop uses existing authenticated `h27-gateway-operator.py` on loopback. Do not arm until connected and initial muted/disarmed state verified. No voice/motor commands.
- Separately authorize recovery `py -3.12 -B firmware/tools/Deploy-H28-Trial.py --restore --port COM3`; confirmation `RESTORE H1.2 RC FROM H28`. Refuse protected changes. Restore exact original sector bytes, compare whole flash to saved H1, then boot H1. Never select H28 VALID or substitute H27 recovery utility.

### H2.8 | One controlled retry after local Stop

H28 physical attempt 1 passed network/WSS upgrade but stopped before operator status. The LCD two-second hold is a one-time consent gesture; after provision acceptance a two-second hold stops the trial, not an expression test. During a connected session use brief taps (about 0.2 s, release) only. H28 has no independent local affection renderer; stopped/disarmed output remains neutral. Do not reset or reflash it. If explicitly authorized, the PC-only retry update adds `Deploy-H28-Trial.py --retry --port COM3`, prompt `RETRY H28 TRIAL`. Read and compare exact full flash (including app), allow only PENDING or ABORTED candidate metadata, write only second sector [0xe000,0xf000), verify all 16 MiB before a single boot. Never change app or use H27 installer. A local marker blocks any further retry. Keep gateway running; repeat existing `--revision H28` volatile provisioning and immediately poll authenticated operator status (before any additional LCD touch). On failure collect H28 telemetry and restore H1 with the approved H28 recovery procedure.

### H2 trial local Wi-Fi profile (optional)

Owner may save an encrypted user-bound profile outside the repository in the existing private pairing directory:

```powershell
$private = "$env:USERPROFILE\KoKoBackup\H27-private"
$pw = Read-Host "Paste Wi-Fi password (English layout)" -AsSecureString
@{ ssid = 'NETIASPOT-2.4GHz-B19AA9'; passwordDpapi = ($pw | ConvertFrom-SecureString) } | ConvertTo-Json | Set-Content -LiteralPath "$private\wifi.json" -Encoding UTF8
Remove-Variable pw
```

The Wi-Fi password is encrypted by Windows DPAPI for this user; the SSID is not secret. Do not copy/upload this file or password, store plaintext, or put it in Git. Use optional `--wifi-profile "$private\wifi.json"` on the existing provisioner instead of typing credentials. Windows PowerShell decrypts only for the provisioner's in-memory use; real USB packet, pacing, pre-validation and physical grant unchanged. If a password error occurred before opening COM3 and before a physical grant, retry provisioning on that same still-LOCKED boot, never reflash/reset to recover an input error. If the trial is already STOPPED or a grant expired, do not resend; follow the approved H1 recovery.
