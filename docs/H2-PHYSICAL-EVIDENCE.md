# H2.8 physical integration evidence — 2026-12-19

## Scope and gate outcome

Physical transport feasibility **PASS** on owner K151 ESP32-S3 (M5Stack StackChan). Application-level authenticated session, command-to-display ACK, physical LCD ingress, Stop state and new session on Host restart were observed. H28 was intentionally temporary/pending OTA; exact H1 restoration passed. Broader AC-010–015, H2 permanent deployment, physical soak, electrical isolation, audio and motion are not closed.

## Exact reviewed build and recovery

| Evidence | Value |
|---|---|
| SDK / libraries | Arduino ESP32 4.0.0, M5GFX 0.3.1, M5Unified 0.3.1, esptool 5.7.0 |
| Image length | 1,167,504 B |
| App SHA256 | `ddd3a48cca8b65a50d0dd62e95d749713bbd5db4250964f4aaacce86822cbad5` |
| ELF SHA256 | `fdc7d32bf18b00dad69d7427451b955818184854b842f88628dbd70c2cd1ec9f` |
| Factory partition report SHA256 | `48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b` |
| H1 saved 16 MiB SHA256 | `83258d34cf80c1233e2fcd3b4a2267161b6d482147d2b8b7bb8466aa7a23211e` |
| Allowed trial write ranges | OTA1 `[0x510000,0x62e000)` (1,171,456 B aligned); metadata `[0xe000,0xf000)` (4,096 B) |

App checksum and SHA256 footer verified; actual uploaded ELF matches the embedded ELF hash. Retained 26 guarded wrappers and no corresponding unwrapped API function symbols; low-level runtime isolation is not universally proven. H28 install and one authorized metadata-only retry verified the entire flash before boot. Retry verified all previous post-trial non-metadata bytes matched and wrote only 4 KiB. H28 recovery read the entire post-trial flash, allowed restoration only when protected regions matched, restored exact H1 app sectors and metadata, then compared all 16 MiB to saved H1 before reset. Owner log: `PASS exact H1 full flash; booting H1. Confirm H1.2 RC telemetry separately.` Confirmation of the latest H1 boot/physical touch remains a separate observation. No factory OTA0, bootloader, partition table, NVS/calibration, security or asset changes observed outside approved ranges.

## Network diagnosis and provisioning

Phone-to-PC SYNs arrived at Wi-Fi NIC, then TCPIP `INET: accept inspection` dropped four packets. Windows WFP reported 21 classified drops by the generated TCP Query User firewall rule for the Host after the owner dismissed the prompt. The owner disabled only that identified local block; the scoped project allow rule, Windows Public profile, default inbound block, firewall, VPN and router settings were retained. Expected direct-IP HTTP 400 on both 2.4 and 5 GHz demonstrated reachability (not a device TLS test). H28 subsequently validated TLS/hostname/date and bearer authentication before WSS upgrade. The original host remains one logical backend; development and Ollama listeners were not opened to LAN.

First H28 boot provision passed, radio counters `assoc=1 ip=1`, WSS `tcp=1 tls=1 ws=1 sessions=1 failures=0 flags=00000000`; device locally STOPPED before operator session confirmation. A second sustained LCD hold is consistent with the stop, but its timing was not established. One approved retry packet failed ASCII validation before USB open; no packet sent. Owner created a Windows-user-bound DPAPI Wi-Fi profile in the private backup directory. Updated PC tool loaded it, paced 511-byte packet, and printed `H28 PROVISION ACCEPTED; WIFI STARTING`. No device credential persistence implemented. Keep encrypted profile/identities and raw evidence outside Git.

## Physical test observations after retry

| Test | Owner evidence | Result |
|---|---|---|
| Local provisioning | Accepted paced frame, fresh session | PASS |
| Application session and heartbeat | Three consecutive connected samples with identical session ID, `armed=false muted=true`, valid memory telemetry | PASS |
| Explicit arm and command admission | `arm: ACCEPTED`; `armed=true muted=false` | PASS |
| Application greeting → physical renderer | `greet: ACCEPTED`; `lastDisplayAck=applied`; owner saw expression change | PASS |
| Physical LCD ingress | Two admitted touch events, `touchCount=2` after brief-tap test; no autonomous local pose change expected | PASS (two admitted, not three) |
| Stop | `stop: ACCEPTED`; connected, `armed=false muted=true` after stop | PASS control state; separate timed visible preemption not measured |
| Restart Host only | Different session ID, connected/disarmed/muted, touch count reset, last ACK null on two polls | PASS fresh session/no stale ACK; negative replay and TTL independently exercised in earlier mocks |
| Recovery | Exact 16 MiB H1 readback and reset | PASS storage recovery; fresh H1 LCD observation pending |

Observed heap during connected test 154,492–154,540 bytes, PSRAM 8,189,852–8,189,932 bytes. No latency percentile, continuous frame-rate, extended stability, physical audio, head touch, RGB, camera or movement measurements. The app retained no permanent gateway/Wi-Fi credentials on-device. No H28 OTA VALID confirmation. Results are evidence from the owner console/manual observation; not a full release qualification.

Next: current [status](STATUS.md), [roadmap](ROADMAP.md), and [runbook](WINDOWS-RUNBOOK.md). Raw console logs, ELF and flash snapshots remain local/private. Do not rerun historical H28 procedures.


## H2.9 permanent OTA1 acceptance — 2026-12-19

See [H2 Stable](H2-STABLE.md) for precise build and runbook. Initial exact install and live reconnect/display passed, but local STOP was reported before eligibility; actual LCD gesture duration unknown. One separately approved retry selected NEW by writing only second OTA metadata sector, with exact full candidate checks before and after the write. First retry exercise timed out before two taps; next exercise succeeded on the same PENDING boot without additional flash writes.

| Test | Owner evidence | Result |
|---|---|---|
| Reconnect beyond historical cap | 6 → 10 attempts while Host stopped, different disarmed/muted session, no stale ACK | PASS |
| Display command | Applied ACK and owner confirmed visible expression | PASS |
| LCD input | Two separately admitted short taps, touchCount=2 | PASS events; no autonomous expression mapping yet |
| Host Stop | Same session, disarmed/muted; owner confirmed neutral pose | PASS |
| Local Stop | HOLD_STOP at 290176 ms, READY at 300349 ms after hold/release; PENDING, STOPPED, zero guard denies | PASS |
| Acceptance | Explicit owner keyword, fresh READY at 344543 ms; entire exact PENDING flash before metadata write; second 4 KiB verified; entire expected VALID flash after write | PASS; protected storage unchanged |
| Reboot | Two VALID/IDLE/locked telemetry samples at 6040 and 8044 ms, error=0, guard_denies=0, heap=264208, PSRAM=8230096 | PASS |

H29 is no longer a trial; ordinary boot selects accepted OTA1. Factory OTA0 is retained. The final state is not a full hardware or production release qualification: physical power removal/reboot, post-accept offline tap and fresh VALID network session, extended soak and future feature gates remain open. No device audio, motion or autonomous reaction implementation. Raw logs/backups, private identity and binaries stay local.
