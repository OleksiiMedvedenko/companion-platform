# Verification — current checkpoint

## 2026-12-18 | monorepo update

- Physical and Windows build evidence is owner-supplied. See [RC results](H1-PHYSICAL-EVIDENCE.md). No fresh hardware operation or ESP32 rebuild for this source sync.
- Native C++ tests passed under g++ C++17 with strict warnings and UBSan, including 21 mock confirmation processes, 512 record mutations, boot checks, seven face groups and twelve pose signatures. Original snapshot auditor self-tests passed 9/9. Node regeneration reproduced both pose files byte for byte.
- H2 offline draft passed five valid messages and fourteen negative mutations plus the Studio mapping and policy check. See [commands](../contracts/device/v1/README.md). No network or physical tests for H2.
- Node 24.24.0 on Linux ran 52/52 Studio tests, tsc --noEmit and ESLint successfully. Vite build blocked by missing native Linux Rolldown binding in the supplied Windows node_modules. No .NET SDK, Arduino CLI or PowerShell in this environment. No fresh .NET, browser or Windows build results. No v0.1 release claim.

## Historical evidence | 2026-12-16

2026-12-16. Consolidated evidence, not a release or deployment approval. The older baseline verification document is retained in the private historical archive under docs/local/archive.zip; this file is the current evidence register. See STATUS.md, A1-LOCAL-AI.md and H1-PHYSICAL-EVIDENCE.md for current evidence and limitations.

| Scope | Result / provenance |
|---|---|
| A1 Release and xUnit | Owner logs: 142/142 pass; build passed |
| A1 real AI | Owner logs: 30/30 explicit locales, 3/3 fallback, 3/3 cold/following |
| A1 web build | Owner-confirmed; separate post-A1 lint output missing |
| Browser / Production | Owner logs: 25 PASS lines, no page errors |
| React pure logic | Prior consolidation from archive (5): 52/52 |
| C++ diagnostic state | Prior consolidation from archive (5): 7/7 |
| C++ static geometry parity | Prior consolidation: 12/12; animation/bounds group PASS; regeneration byte-identical |
| Guard ESP32 | Owner build: 478496 B, checksum and digest valid; actual build ZIP unavailable for new review |
| Physical H1 | First boot display/blink/PSRAM, partial LCD gesture response; rollback observed; complete acceptance open |
| H2 | No frozen device/v1 or transport |

## This maintenance increment

- Original Stage/Select Python scripts: synthetic `--self-test` passed, no USB. Original Collect PowerShell reviewed, not executed (Windows SDK unavailable).
- New offline auditor: `python firmware/tools/Audit-KoKoH1-Offline.py --self-test` — 9 tests passed. Real stage and post-boot snapshots not supplied here. No hardware commands.
- Ignore rules: 20/20 isolated `git check-ignore --no-index` checks passed. React `npm test`: 52/52. GCC C++17 strict warnings and UBSan: 7/7 diagnostic tests, 12/12 static geometry and animation smoke PASS. No code change to application or rendering.

Remaining foundation gates: supported clean dependency installation/audit, dedicated post-A1 lint and I-005.5 proxy smoke evidence, accessibility review, remote CI evidence. Previously missing baseline topical docs and ADRs are restored in this documentation increment. Historical records do not supersede current gates. v0.1 gate remains open. No new firmware, backend, frontend or device deployment tests in this increment.

## Owner offline audit — 2026-12-16

- Python 3.12 synthetic self-tests: 9/9, 0.190 s.
- Actual saved staging artifacts: reviewed hashes and image-only change verified.
- Saved OTA metadata: seq 1 VALID (2), seq 2 ABORTED (4); both CRCs OK.
- No complete post-boot snapshot supplied: full post-boot Flash audit NOT performed. This does not establish current device bytes, calibration preservation after runtime, or a full recovery test.
- No USB, reset or Flash write performed by the offline auditor.

See H1-PHYSICAL-EVIDENCE.md for the physical gate and the private evidence file for the owner terminal summary.

## 2026-12-18 | Voice preview and offline model

Linux with Node 24.24.0, from src/Companion.Web, ran node --experimental-strip-types --test (56/56), node node_modules/typescript/bin/tsc --noEmit and node node_modules/eslint/bin/eslint.js . successfully. Vite build blocked by missing Linux native Rolldown dependency in supplied Windows modules. From root, python scripts/verify-local-tools.py passed four synthetic tests, node scripts/verify-h2-lifecycle.mjs passed six model tests, and existing display schema and Studio checks passed. No Windows launcher, browser audio, real serial, .NET build, Wi-Fi or motion result from this run. See ADR-0014 and WINDOWS-RUNBOOK.md.

2026-12-18 | LCD clarification. Six local tool tests and 56 Studio tests passed. TypeScript and ESLint passed. Ten VALID samples without a real tap were reproduced synthetically. Fresh on-device observation remains open.

## H2.1a | 2026-12-18

- Python schema validator: 5 valid / 20 invalid mutations passed. Node 24.24.0 Studio mapping PASS, lifecycle model 6/6 PASS; local tool tests 6/6 PASS.
- GCC 14.2.0 native C++17 `display_window_test.cpp` with `-Wall -Wextra -Werror -pedantic -fsanitize=undefined`: PASS for three mapped poses (107/119/184 dots sampled), bounds, single slot, expired/future anchor, Stop, stale generation, disconnect and clock regression. Existing `studio_geometry_test.cpp`: 12/12 geometry fixtures and animation PASS.
- .NET candidate probe not run here: SDK absent. `python scripts/verify-h2-host.py` builds and executes a non-listening probe and compares frame data to the shared fixture. This is separate from historical 142/142 A1 results.
- No device access, flash, SDK update, physical screen test, network benchmark or deployment approval. H1 sketch, Host routes, Studio runtime and existing dependencies unchanged.

## H2.1b | 2026-12-18

- Owner Windows H2.1a evidence: `Verified 17 source files; updated 17`, 6/6 Node lifecycle, Studio fixture PASS, .NET Release build in 7.6 s (Domain, Application, Host, DeviceProbe), `PASS host candidate (10 assertions); serialized fixture equal`. No device access.
- `python -B scripts/verify-h2-session.py`: candidate revision verified, 11 valid messages, 18 invalid schema mutations, 6 encoding negatives PASS. Uses Python 3.12 with jsonschema 4.26.0.
- GCC 14.2.0 C++17 `-O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined`: native `session_window_test.cpp` PASS (auth, fresh welcome, heartbeat, sequence, bounded 256 IDs, display slot, Stop, mute, TTL and reconnect). Separate `session_trace_probe.cpp` compiled with the same flags.
- `python -B scripts/verify-h2-wss-mock.py <native session_trace_probe>`: actual loopback TLS WebSocket exchange twice with distinct session UUIDs, simulated C++ geometry submission 119 dots and matched ACK, Stop/clear; missing/incorrect auth, path isolation, untrusted CA, wrong SAN, duplicate JSON, binary, oversize, wrong sequence and old session rejected. websockets 16.0 and cryptography 50.0.0 used only in optional test harness; no new runtime dependency or upstream implementation copied. Real physical resource guarantees, LAN performance, TLS firmware and current Host transport remain untested. Mock ACK means simulated geometry submission only.
- New .NET `DeviceSessionProbe` not compiled in this executor (no SDK). `python -B scripts/verify-h2-session-host.py` validates revision, builds probe into temp, exercises trace/negative codec checks. `python -B firmware/tools/Inspect-KoKoH2-Sdk.py` inventories pinned SDK headers/flags offline; on this executor reports core unavailable; owner results needed. No USB, flash, Wi-Fi, NVS or security-setting changes. Do not deploy the candidate.

## H2.2 | 2026-12-18

- Owner Windows H2.1b evidence: `Verified 22 source files; updated 22`, .NET 10 Domain/Application/Host/DeviceSessionProbe Release build in 6.1 s; `PASS inbound codec and ordering: 6 inbound, 12 schema negatives, direction/auth/hash/sequence checks`; candidate revision verified. Read-only SDK inventory found `NetworkClientSecure.h` SHA prefix ee6c21548d05d5fb, `WiFiGeneric.cpp` df5426b0092e48f3 with `cfg.nvs_enable = false` and RAM storage, `STA.cpp` 8e10590a2f347fd9; no target SDK headers/config found under earlier path pattern. No device I/O.
- H2.2 local regression: Python session schema/revision 11 valid/18 malformed/6 encoding PASS; previous real WSS/native fixture x2 119 dots, auth/route/cert/frame/session failures PASS; native session test PASS. Firmware and wire bytes unchanged. New Python runner/inventory syntax PASS.
- `python -B scripts/verify-h2-gateway.py` is the new owner-side executable check; builds `DeviceGatewayProbe` and actual Host/Application in a temporary directory, runs a real two-loopback-listener Kestrel integration with ephemeral TLS CA/credentials. .NET SDK not installed in this executor, so new C# compilation/tests are NOT yet executed. Regression here does not establish new gateway correctness. No package install, LAN binding, hardware, recording, eFuse, OTA or NVS changes.

## H2.3 | 2026-12-18

- Owner Windows H2.2: `Verified 18 source files; updated 18`, .NET 10 Domain/Application/Host/DeviceGatewayProbe succeeded in 6.5 s, `PASS real HTTPS route isolation, separate operator/device auth, untrusted certificate`, `PASS real .NET WSS: heartbeat, disarm/arm ACK, Application command, LCD telemetry, Studio Stop, fresh reconnect, malformed/oversize close`; revision `811056551580`. SDK inventory `esp32s3-libs/4.0.0/dio_qspi/include/sdkconfig.h` SHA prefix `999f8861717c780a`, PHY and Wi-Fi NVS flags enabled, HAVE_TIME enabled, no esp_websocket_client.h found. Radio still unstarted.
- GCC 14.2.0 C++17 `-O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined`: `device_wire_probe.cpp` compiled; `device_client_test.cpp` PASS actual submit ACK, duplicate, Stop clear, deadline equality, failed draw, late draw, invalid wire neutral. 2000 deterministic altered JSON inputs completed without UBSan output. `device_wire_compile.cpp` compiled to native object with `-std=gnu++17 -Os -Wall -Wextra -Werror -c`; not ESP firmware.
- `python -B scripts/verify-h2-wss-mock.py <device_wire_probe> --json-device`: 5 gateway JSON shapes accepted, 6 wrong directions and 13 malformed mutations rejected, ASCII escaped key recognized; actual native JSON encode/decode across real TLS WSS exchange x2, ACK after simulated geometry submission, Stop, fresh sessions; auth, route, CA/SAN, bad encoding, binary, oversize, wrong sequence and old session rejected. Python transport is a test harness, no ESP SDK WSS runtime. No physical display result or latency claim.
- `python -B firmware/tools/Review-KoKoH2-Radio.py` checked Python syntax only here. Owner Windows must run actual pinned Xtensa object compilation and archive/relocation inventory; local report named H23-radio-static-review.txt. No firmware image produced by this tool. No new runtime dependency, no radio, calibration, NVS, USB or deployment action.

## H2.4 | 2026-12-18

- Owner H2.3 report: 14/14 source files updated; 57,980-byte Xtensa object compiled; sdkconfig SHA256 `999f8861717c780a2668ee8977fd96b63cd60c48c807b675dac7175620dad06d`. PHY archive reports same-member calibration load/store relocation and external NVS calls. NVS archive references partition writes/erase, partition target references raw flash write/erase, Wi-Fi adapter references NVS. X.509 time symbols alone do not prove date enforcement.
- Native C++17 g++ `-Wall -Wextra -Werror -pedantic -fsanitize=undefined`: `radio_station_test.cpp` PASS 10 credential bounds; `websocket_frames_test.cpp` PASS fragmentation, controls, masking (known RFC example), UTF-8, malformed/oversize close; `certificate_time_test.cpp` PASS calendar/interval/leap-day, unknown/stale/regressing time and validity boundary checks. No target execution. 
- New Windows link review tool syntax verified locally. Target SDK and Arduino CLI absent in this executor: full firmware linking, actual installed API signatures, relocation/call coverage and TLS callback against real certificates require owner-side results. This review is deliberately non-deployable; no flashable binary is retained, no physical Wi-Fi or backend integration, no actual WSS handshake, no fresh mask generator and no time provisioning. Existing H1.2 RC, factory OTA0, Host and protocol bytes unchanged.

## H2.5 | 2026-12-18

Owner H2.4: full link and 3 Xtensa test objects PASS; ELF SHA confirmed against archive, partition SHA 48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b. Local readelf -sW of actual ELF identifies real nvs_set_i8, nvs_set_u16, esp_phy_load_cal_data_from_nvs, esp_phy_store_cal_data_to_nvs, low-level flash and OTA functionality. No unwrapped esp_partition_write/write_raw/erase_range or esp_flash_write/erase_region/erase_chip/write_encrypted function symbols. Add integer setter wraps; no API absence or map evidence proves every runtime path. C++17 g++ -Wall -Wextra -Werror -pedantic -fsanitize=undefined websocket_upgrade_test.cpp PASS bearer and exact path, strict 101/accept, duplicate, extension, subprotocol, body and size negatives, private IPv4 gate. No actual TLS handshake executed in this executor. Target Mbed TLS/PSA SDK compile/link pending owner; test objects are not executed. No firmware upload.

## H2.6 | 2026-12-18

- Owner H2.5 build/link and four Xtensa objects PASS, ELF hash verified locally. Readelf actual symbols: real nvs_set_i8/u16 absent; no real guarded NVS/partition/raw flash write symbols retained. GNU map cross-reference: __wrap_nvs_open and __wrap_nvs_set_blob referenced by libesp_phy.a(phy_init.c.obj), libesp_wifi.a(esp_adapter.c.obj), libtfpsacrypto.a(esp_psa_its.c.obj); __wrap_nvs_set_u32 referenced by PHY/M5GFX; __wrap_esp_partition_write referenced by coredump, NVS, partition, OTA and Arduino core. Not proof against every low-level/ROM path.
- Native C++17 g++ -Wall -Wextra -Werror -pedantic -fsanitize=undefined device_pump_test.cpp PASS hello, heartbeat, applied ACK, independently expired pose under network silence, batched Stop, stale epoch, queue age/overflow. Existing device_client_test PASS. One initial fixture assertion expected affection for greeting; corrected test to canonical happy mapping (no behavior change).
- Native device_pump_probe.cpp compiled and scripts/verify-h2-wss-mock.py --pump PASS actual TLS WebSocket mock x2, simulated geometric submission ACK, Stop and fresh reconnect, 5 gateway JSON shapes/6 wrong directions/13 malformed cases, 2000 altered JSON samples, pre-upgrade auth, route isolation, untrusted CA/wrong SAN and duplicate/binary/oversize/sequence/old-session rejections. Python transport is a test harness, NOT ESP Mbed TLS socket execution. No physical Wi-Fi/output or timing measurement.
- Offline identity builder exercised in memory: private DER CA, DNS SAN leaf, encrypted PFX readable, SHA256 device token digest, CA size bound and invalid bind inputs PASS. No persistent test credentials, no OS trust or listener changes. New .NET bind validation and current gateway probe require owner Windows SDK (dotnet unavailable here). New Arduino link requires owner SDK; no USB/flash, no H1 runtime change.

### H2.6a | Target compilation hotfix

Owner H2.6 target cross-compiled both device pump test/probe objects, then Arduino compilation stopped in NetworkWorker.cpp: anonymous-namespace object `pipe` conflicted with the POSIX SDK function `int pipe(int*)` in the global exported functions. The transactional source updater restored H2.5 files. No output ELF/report, Host probe or device access occurred. Rename the object to `devicePipe` throughout; no behavior, toolchain, firmware or deployment change. Reproduced the exact name ambiguity with native GCC and unistd.h plus minimal SDK declarations, then corrected file passes -fsyntax-only with the same declarations and warnings-as-errors. Actual ESP32 target link and .NET regression await owner retry.

## H2.7 | 2026-12-18

- Owner H2.6a full ESP32 target link and actual .NET WSS loopback report PASS. Independently hashed uploaded ELF and inspected its symbol/map evidence; the known guarded APIs are wrapped, while lower-level ROM/driver paths remain an uncertainty.
- Native GCC C++17 warnings-as-errors executed the USB provisioning test with bytes generated by the Python packet builder: exact payload, bad CRC, invalid magic, 2 s timeout and credential wipe passed. TrialMain and NetworkWorker passed native syntax checks using deliberately minimal mocked SDK declarations (not an ESP32 compile).
- Python source compiled and synthetic flash preflight passed expected OTA records and rejected protected NVS byte change. Actual owner app identity, live flash comparison and target trial link pending. H2.7 source sync must not write flash.
- Physical trial acceptance (future explicit approval): record guarded OTA1 PENDING, actual safe neutral face and stable display, local hold/release, private WSS authentication, host command/ACK and physical LCD event, Stop/Mute and gateway/Wi-Fi interruption without stale replay; measure handshake, ACK latency, heap and reconnect from actual logs. Restore previous H1 and verify byte-for-byte flash and subsequent H1 boot. Fail/stay in loader on any unexpected protected-region delta. No claimed physical performance.

### H2.7 deployment preparation

Actual target link, app/ELF hashes and owner live read-only preflight PASS. Actual trial app is 1,165,216 B; erase-sector-aligned extent [0x510000,0x62d000). Only other writable extent is [0xe000,0xf000). Four synthetic deployment tests passed: exact install/restore with PENDING record, changed pre-install baseline denial, protected-region delta refusal during restore, corrupt app readback does not select or boot trial. No physical deployment, LAN exposure or flash restoration evidence yet.

### H2.7 physical attempt 1 / paced retry candidate

Owner install wrote 1,167,360 aligned OTA1 bytes and 4,096 metadata bytes; all 16 MiB matched expected staged flash prior to boot. Physical face and LCD grant observed. Provisioning returned Trial refused packet and passive telemetry confirmed stopped/IDLE, no radio startup observed; no physical gateway evidence. Actual installed cable supports full read/write and serial telemetry; USB receive overflow is possible but not proven. The unpaced host wrote a single full frame; current upstream HWCDC implementation can drop data if its receive queue is full. Verify installed SDK implementation before changing firmware. PC-only pacing 32-byte bursts, 25 ms spacing, 1.65 s bound maintains firmware's 2 s frame timeout. Mock bounded RX shows exact paced delivery vs dropped unpaced bytes; short write and deadline rejected. Six deployment tests pass, including exact PENDING metadata-only retry and mutated app rejection. No retry performed yet.

## H2.8 diagnostic candidate

H27 retry exact 4 KiB metadata write and full-flash pre-boot verification PASS. User reports 512 bytes paced, H27 PROVISION ACCEPTED; WIFI STARTING. Live Host operator status connected=false; subsequent radio worker stopped with error=0. No radio association, IP or TLS success claimed. Previous guards and full pre-boot comparison preserved; post-radio flash safety remains to be verified by H1 recovery. New diagnostics do not relax any validation or introduce storage. Native diagnostic/counter test PASS; mocked SDK syntax of TrialMain and NetworkWorker PASS; existing device pump, pacing and deployment tests PASS. Espressif ESP-IDF event documentation confirms STA disconnect reason and IP_EVENT_STA_GOT_IP semantics, actual SDK compile required for added event functions. No target build or physical H28 result claimed.

### H2.8 owner build, restored baseline and LAN evidence (2026-12-19)

- H27 post-radio restoration compared all 16 MiB exactly with existing reviewed H1 snapshot SHA256 83258d34cf80c1233e2fcd3b4a2267161b6d482147d2b8b7bb8466aa7a23211e; owner reports H1 face and LCD touch work. This is observed storage evidence for those trials only.
- Phone WLAN TCP SYN reached PC; PktMon reported four TCPIP receive drops `INET: accept inspection`. Netsh WFP event output found 21 classified drops by the same local TCP Query User filter (runtime ID 106939). Exact Host executable path matched scoped allow rule. Removed conflict by disabling only the matching automatically generated local TCP block rule; Public profile and firewall remain enabled. HTTP 400 Invalid Hostname on both bands after fix, as expected for direct IP rather than configured gateway Host. No device WSS success established.
- H28 actual BIN SHA256 ddd3a48cca8b65a50d0dd62e95d749713bbd5db4250964f4aaacce86822cbad5 (1,167,504 bytes); actual ELF SHA256 fdc7d32bf18b00dad69d7427451b955818184854b842f88628dbd70c2cd1ec9f (17,344,464 bytes); report bytes match evidence archive. ESP32-S3 header DIO/16 MiB, six segments, entrypoint 0x40375a60, image XOR checksum 0x59 and trailing SHA256 verified independently; ELF hash embedded in app matches, Xtensa ELF entry point agrees. Partition SHA256 48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b matches earlier report. Actual readelf: 26 guarded wrapper functions retained, no corresponding unwrapped API function symbols; low-level paths and runtime flash safety unproven.
- `python -B firmware/tests/test_h28_deployment.py`: 6 synthetic tests (install/restore, changed baseline, protected delta, new extent boundary, exact padding/factory protection, bad readback). `test_h27_deployment.py`: 6 PASS; `test_h27_paced_provision.py`: 2 PASS. No USB, flash or real network access by these tests.
- H28 physical gate remains open. Approved write extents only OTA1 [0x510000,0x62e000) and second metadata [0xe000,0xf000). Full live check and exact preboot readback mandatory; restore full H1 after trial and stop without writes on protected-region change.

### H2.8 physical attempt 1 / one metadata-only retry candidate

Owner installation exact preboot image and write bounds PASS, volatile provision accepted (511 paced bytes). Actual H28 serial reports successful association, IP, TCP, TLS with flags zero, WebSocket upgrade/session root and no WSS failures. Host authenticates Bearer before upgrade; application hello/welcome/ACK not evidenced. `state=3` at 145 seconds with worker stopped and no radio failures; local hold-to-stop path is consistent, owner may have held LCD again. Not definitive input timing. H28 retry passes ten synthetic tests (prior six plus same-image retry/second attempt denial, mutated app rejection, protected delta denial and metadata-only device command enforcement). No actual retry or protected storage comparison yet; that happens before an explicitly authorized metadata-only retry.

H28 PC-only profile change: six PC pacing/profile mock tests PASS; no USB or real DPAPI runtime in Linux executor. Prior ten H28 deployment tests still pass. WPA2 printable ASCII constraint unchanged; invalid input fails before opening USB. The encrypted password is bound to the local Windows account/PC; never upload the private profile.

## H2.8 physical feasibility checkpoint | 2026-12-19

See [H2 physical evidence](H2-PHYSICAL-EVIDENCE.md) for complete exact-image, LAN, authenticated session, ACK, two LCD events, Stop state, fresh reconnect and byte-exact H1 restoration results. PC Wi-Fi DPAPI profile was actually decrypted and provision accepted on owner Windows. Ten H28 synthetic deployment tests, six H27 deployment tests and six PC pacing/profile tests passed in the last increments; two target object probes compiled but were not executed. No firmware rewrite at repository checkpoint. Full current backend/frontend regression and permanent device acceptance remain open.

## Repository checkpoint and integration runner correction | 2026-12-19

Owner Windows `dotnet test Companion.slnx -c Release`: 142 passed, zero failed/skipped. Studio `npm run lint`, `npm test` (56 passed, zero failed/skipped), `npm run build` (TypeScript and Vite 8.4.3) passed. Seven reviewed local commits were created with clean tree, ending at `d4f5396`. Subsequent GitHub Integration CI built .NET and Studio and installed Python requirements but stopped at Playwright 1.57.0 Chromium dependency installation on Ubuntu 26.04 x64; `verify-i0056.py` did not execute. Pin only the browser-and-isolation job to `ubuntu-24.04`; keep Playwright and all test steps unchanged. Remote workflow rerun and release gate remain pending. No firmware or hardware operations.

## H2.9 Stable candidate source | 2026-12-19

Native GCC strict warnings/UBSan: 12 portable executables PASS, including fresh boot gesture, pending expiry, VALID lifetime, bounded stable retry, existing protocol/TTL/Stop/codec tests and per-epoch applied/touch/disarm review evidence. Four actual worker-source mock scenarios PASS (four historical attempts, eight stable attempts with fresh epochs, trusted clock expiration, failed cleanup blocks quiescent acknowledgement). 28 Python mock/pure tests PASS (6 H29 exact image plan, 10 H28 deployment, 6 H27 deployment, 6 paced provision/DPAPI). Existing schema validator: revision 811056551580, 11 valid/18 schema negative/6 encoding negative PASS. H29 setup/loop and H28 entry point syntax checked against minimal SDK declaration stubs, not target build or execution. New `scripts/verify-h29-native.py` automates portable regression including synthetic fixture; repository CI configured but remote result unobserved. Target Windows build and actual H29 image/ELF review, PENDING trial, PC acceptance and VALID cold boot remain outstanding. No device access or flash writes.

## H2.9 Stable owner target build and deployment preparation | 2026-12-19

Owner Windows compile and six image-plan tests passed; four Xtensa test/probe objects compiled (not executed), sketch 1,168,551 B, static globals 99,408 B. Actual uploaded app 1,168,704 B SHA256 `928a31d2a8927a1a4ab50b3d30a8e50d1e1a8c77898c7b26203fe8e9ccb8f32f`; ELF 17,359,172 B SHA256 `196fd0864d0fb851a1e862823259900b0b283cd197a7d32be390648ce7eafb4d`; report SHA256 `e86c9e2c0a0e8927fe509eade47179672c5b30d2e7a59fcbd60f93452f892686` matches archive copy. Independent BIN header/segment boundary, checksum 0xbe, footer SHA256, embedded ELF SHA256 at offset 176, Xtensa entry 0x40375a60 and 26 linked deny wrapper symbols (no corresponding real guarded symbols) verified. Reviewed partition SHA256 and exact aligned OTA1/meta ranges unchanged from H28. Same-object/ROM and runtime storage paths not universally proven.

New pinned deployment/acceptance/recovery tool: 12 synthetic tests PASS (exact install/accept/restore, changed baseline/app/protected/metadata rejection, duplicate acceptance refusal, bad readback never boots, acceptance command boundary, review parsing and receipt freshness, guided review success/failure Stop). No USB or physical writes by these tests. Native CI runner now includes 40 Python tests, 12 portable executables and 4 worker scenarios; target code/firmware image not modified by this increment. Separate install and acceptance confirmation required. Live exercise and permanent VALID observation pending.

## H2.9 first physical trial and retry preparation | 2026-12-19

Owner exact preboot H29 staging PASS; DPAPI USB provision accepted (511 bytes). Authenticated session and new disarmed/muted session observed after Host interruption; attempts increased from 4 to 8. Greeting ACK applied and physical face change confirmed. Two LCD events not observed; Host Stop could not be sent. Serial at ~390–394 s shows PENDING/STOPPED, review WAIT, error and guard denies zero, 9 attempts, 1 association/IP, 3 WSS sessions, 6 failures, flags zero. Could be a long LCD press; no captured gesture duration. No acceptance or post-trial full flash comparison performed.

PC-only one metadata-sector retry and explicit tap progress prepared: 18 synthetic deployment tests PASS (previous 12 plus metadata-only exact PENDING/ABORTED, duplicate/other state/changed bytes/receipt rejection, failed readback no boot, lost LCD session). No new firmware image, no hardware action by tests. Retry requires explicit owner consent, exact live image and matching old journal; acceptance criteria unchanged.


## H2.9 permanent accepted checkpoint | 2026-12-19

Owner verified 18 synthetic retry/deployment tests and pinned offline plan; independent complete native suite passed 12 portable executables, 4 worker scenarios and 46 Python tests. Exact H29 metadata-only retry confirmed on physical device. Final exercise: attempts 6→10, fresh disarmed session, applied greeting and visible expression, two LCD events, Host Stop and physical neutral, HOLD_STOP→READY with zero denies. At 344543 ms fresh READY accepted by owner keyword. All 16 MiB exact PENDING comparison PASS; only second 4 KiB written, entire VALID image readback exact; protected storage unchanged. Reboot observed two VALID/IDLE samples (6040/8044 ms, zero errors/denies). See [physical evidence](H2-PHYSICAL-EVIDENCE.md). No more deployment/retry/acceptance needed. Full cold power-cycle and fresh VALID network smoke, extended soak, and broader release remain open. No code change since the pinned H29 build; this checkpoint is documentation and scoped commit tooling only.

## H2.10 physical Studio source | 2026-12-19

Node 24.24: 66/66 tests PASS (previous 56 plus 10 physical device contract, local real HTTP middleware admission/disabled/Stop ordering, UI session cancellation, locale and explicit API receipt tests; synthetic operator credentials only). No USB or physical device access. Actual .NET loopback probe extended for session-bound success and malformed/stale rejection; not executed in this executor (no .NET SDK). Offline `npm ci` failed ENOTCACHED, so TypeScript/ESLint/real Vite build and Playwright preview-disabled assertion require the owner Windows dependencies or CI. The patch runs Node tests, lint, build/typecheck and real .NET loopback gateway probe on Windows, with no device. Real VALID pairing and physical Studio smoke open. No H29 image, TLS configuration, protocol or firewall changed.

## H2.10 owner Windows / actual Studio | 2026-12-19

Owner ran source update: 29 files, Node 66/66, ESLint, TypeScript and Vite 8.4.3 production build PASS (52 modules). Real .NET loopback gateway probe built in 15.6 s with private IPv4/HTTPS route isolation/separate auth, heartbeat/disarm/arm ACK, Application command, LCD telemetry, Stop, fresh reconnect, malformed/oversize close PASS; extended session header assertions completed within probe. Before provisioning ordinary PowerShell could not open protected `device.json`; same-user elevated PowerShell loaded private DPAPI profile and successfully provisioned 511 paced bytes, no ACL changes. Actual React Studio showed connected/armed/unmuted, LCD count 7, heap 154516 B, PSRAM 8189892 B, applied ACK. Subsequent screenshot showed count 8 and disarmed/muted, Greet disabled. Owner reported success. Screenshot does not independently show the physical face; full cold-power-removal VALID serial, extended soak and preview browser CI remain open. No new flash operations.


## H2.11 LCD reaction and combined launcher candidate | 2026-12-19

Node 24.24: 67/67 tests PASS (includes applied LCD count and legacy upstream rejection, in addition to the prior 66). Existing wire revision and firmware source unchanged. Expanded Domain/Application/validator tests and real loopback gateway probe cover fresh/busy/stale/duplicate/rapid/disarmed LCD events, command correlation/ACK count, Stop, authorization and fresh session. .NET SDK, installed npm dependencies and Windows PowerShell unavailable in the local executor; Windows suite, lint/typecheck/build, script parser and owned-process start/stop smoke remain pending. Applying the patch runs regression and parser checks, not the launcher, USB, firmware or device. Physical visible affection, ACK count, Stop and combined launcher shutdown require owner observation. No H2.11 acceptance claimed.


## H2.11 owner Windows and physical LCD evidence | 2026-12-19

Owner patch: 28 files verified and updated. Node 67/67, ESLint, TypeScript/Vite (52 modules), .NET 145/145, PowerShell parser (syntax only), isolated real HTTPS/WSS probe (auth/route isolation, Application greeting/LCD reaction, ACK correlation, stale/duplicate/rapid/disarmed tap suppression, Stop, fresh reconnect, malformed/oversize close) PASS. Physical Studio screenshots: connected, armed/unmuted, 4 LCD taps and 3 applied LCD reactions; later connected, disarmed/muted, 24 taps and 13 applied reactions; latest ACK Applied, heap 154528 B, PSRAM 8189932 B in both. Owner saw touch reactions and Stop suppression, and greeting returned after waiting. Domain greeting cooldown is 30 s, touch cooldown 2 s; timing was not measured on device. Owner did not explicitly confirm launcher Ctrl+C cleanup or USB-disconnected powered operation. Do not mark those passes. H29 firmware unchanged, no new flash operations. Next H2.12 explicit physical expression audition, separately reviewed versioned wire/firmware and deployment.


## H2.12a source candidate | 2026-12-19

Offline schema check: pinned legacy 811056551580, expression cf39e9aef47d, 12 pose schemas and 16 schema negatives PASS. GCC C++17 strict warnings and UBSan: explicit expression candidate rendered/submitted all 12 through DeviceClient and checked correlated applied ACK, duplicate, Stop, disarmed, expiry, disconnect and malformed commands; legacy build rejected all 12 new commands. Existing H29 native regression PASS: 12 portable executables, 4 worker scenarios and 46 Python tests. CI includes both profiles and the extension schema check; remote run pending. New target build mode selects a distinct H212 compile profile and artifact names; Xtensa link/guard review, Host/Studio dual revision and physical acceptance pending. No USB or flash operations.


## H2.12a Windows target build and independent artifact inspection | 2026-12-19

Owner installed jsonschema 4.26.0 and reran: all 12 pose schemas, 16 negatives and both revisions PASS. Five Xtensa test/probe objects compiled (not executed), sketch 1,168,991 B, globals 99,408 B, full ELF link and expected symbols PASS. Independent review of the submitted report, app and evidence archive: exact report matched archived copy; all 26 guarded wrappers present with no corresponding real linked symbols; application ESP32-S3 header, segment checksum 0x93, appended SHA-256 and embedded ELF hash verified; H212 label and exact extension revision present. Partition table unchanged from expected baseline. This is target link evidence, not proof of universal runtime flash isolation.

| Artifact | Bytes / SHA-256 |
|---|---|
| H212-expressions-app.bin | 1,169,136 / `a3178241c6d20113b2a57352f2e0eb7ec8b3d23aef3ac58af4c1d44aaaf8f790` |
| KoKoH212Expressions.ino.elf | 17,365,960 / `e231ab51f5143988d9a2267a876426d8c5186736a73d77305e4c0d950d3f7229` |
| Review text | `155268b1514c988e9feb9d2667e6ffad2e14dce072a3f2fe5712a77163e7e783` |
| Evidence ZIP | `d10d94e98013fbe7afea6c68dbcd04ae648d83ffd1f38d36b1848a5bd3a8ead3` |
| Partition table | `48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b` |

No device accessed; H29 remains installed. Do not deploy the candidate yet.

## H2.12b Host/Studio source candidate | 2026-12-19

Node 24.24: 70/70 tests PASS. New checks cover all twelve strict action paths, capability/arm/slot status, rejected path/session, projection of known ACK fields and Stop preemption of an in-flight browser expression. Both wire revision hashes, firmware/Studio/Host pose table identity and schema checks PASS. New .NET expression tests and real loopback WSS probe cover strict revision negotiation, H29 denial, H212 explicit frame/TTL, session identity, correlation, busy, cancellation and fresh reconnect. .NET SDK and installed frontend build dependencies unavailable here; expanded .NET/loopback, lint/typecheck/Vite build pending Windows run. These are source-only modifications, H212a firmware artifacts unchanged. No USB, flash, production deployment or physical acceptance.


## H2.12b Windows and legacy GUI evidence | 2026-12-19

Owner: 22 source files updated. Schema PASS, .NET 162/162 PASS, Node 70/70 PASS. ESLint initially rejected a destructured unused test variable. Replaced only the test header omission logic with a cloned object and delete; local Node rerun 70/70 PASS. Owner lint PASS, TypeScript/Vite (52 modules, 911 ms) PASS. Real loopback WSS probe PASS exact legacy/extension revision, session-bound frames, no semantic mutation, busy/correlation/Stop and late ACK, route isolation and authentication, existing greeting/LCD paths and fresh reconnect. Screenshot: connected H29, disarmed/muted, heap 154528 B, PSRAM 8189720 B, 12 expressions disabled. No fresh owner Greet/tap/Stop outcome explicitly supplied for this screenshot; prior physical H2.11 evidence remains valid. No hardware writes.

## H2.12c exact recovery preflight source | 2026-12-19

Eight synthetic Python tests PASS (exact previous image, NEW/PENDING/VALID and recovery extent, protected mutation refusal, read-only command guard, wrong security/geometry rejection, offline app/previous hash checks, private copies/receipt and mismatch refusal). Prior H29 image-plan 6 and deployment 18 tests PASS. CI native policy now runs the new read-only mock tests. Current package applies lint test fix idempotently and validates previous accepted H29 readback and actual H212 app/report offline. Actual owner's offline plan and read-only 16 MiB preflight not yet observed. This package has no device write adapter and does not reset or otherwise alter runtime at offline plan. Snapshot is separate explicit read-only USB operation.


## H2.12c owner read-only preflight | 2026-12-19

Owner Windows: 12 paths verified, 11 updated (lint fix already applied), 8+6+18 mock tests PASS; offline plan PASS and actual full 16 MiB read-only live comparison PASS, both H29 recovery copies verified, protected bytes match, ROM loader active. Combined launcher printed Host shutdown after Ctrl+C; no independent remaining-listener probe. No flash writes. Private recovery directory H212-before-5v1xggz7; raw files stay local. Reviewed receipt hashes:

- H29 live: `c546b0b89338b9e71a3ba7ce94f0c6f613c337ec3ca5ba948e7d25e635f45fcf`
- H29 app extent: `daa749fa22e04e81a2af2af2167cb1349635933608d0783bf3d0587a69bb784e`
- H212 NEW: `3027737ee562159c47e2bd305a20c08c0aed45a445b16a849e5e6acdad1ebb4c`
- H212 PENDING: `8d9e083700e63ca7a99abbe0b0ba2d8b6fa8be9ab79e12c7fdcfdfbf4d149c4c`
- H212 VALID: `b568d637598c80dddfd21f7be74c19c89839916c39bbe867e796a7dd9100c845`

These are owner tool outputs, not independent full raw byte inspection; deployment revalidates the private bytes and exact candidate plan before any writes.

## H2.12d deployment source | 2026-12-19

Nine synthetic deployment tests PASS: exact writes and boot, duplicate denial, live mismatch, app/full readback failure, PENDING-only metadata acceptance, exact restore and protected-byte refusal, READY eligibility. H29 existing pinned esptool adapter reused only as hardware boundary with same sector range. Actual H212 install, twelve pose review, reconnection, touch/Stop, final VALID acceptance and post-accept cold boot remain open. No target binary/firmware source changes.


## H2.12d physical trial / H2.12e delayed finalization | 2026-12-19

Owner full exact H212 staged preboot PASS, reviewed app and second metadata only. Initial provision grant timed out (no packet); later H212 PENDING/IDLE telemetry, error/guard denies zero, visible moving eyes. Provision accepted on same boot; H212 connected, authenticated expression capability shown in Studio. First review restart timed out without issuing poses; second review fresh disarmed session PASS. All 12 requested poses returned applied ACK and owner confirmed them; Happy confirmation included an explicit manual check recommendation after owner initially missed the short presentation. Two LCD reactions, Host Stop and owner confirmed neutral. HOLD_STOP at 565876 ms, local hold reached READY at 580072 ms, PENDING, STOPPED, zero error and guard denies. Complete local review receipt saved for distinct sessions. Typed original acceptance rejected after 600 s (no flash access/write). Later observed PENDING, STOPPED, WAIT at 724871/726875 ms, same zero error and guard denies, radio attempts 7, WSS sessions 3, historical stage OPEN, 4 failures during reconnect, unchanged across both samples. No claim of independent raw flash inspection here.

H2.12e decision: retain original fresh READY acceptance unchanged. For this single exact completed review, explicitly permit later PC metadata finalization after runtime expiry ONLY with pinned receipt (all poses/taps/both stops, distinct sessions, READY before deadline), exact later stopped telemetry (two increasing uptime samples at or after 726875 ms, zero errors/denies, unchanged radio/transport counters), matching H29 recovery / full candidate hashes, matching device, exact full PENDING flash before metadata write, and exact full VALID flash before reboot. No runtime extension, new radio activity, reset, review fabrication, or generic timeout waiver. New typed authorization required. Six synthetic tests PASS; actual finalization and post-accept VALID monitor pending. Same protected ranges.

## H2.13 visual candidate | 2026-12-19

Owner H212 monitor showed fresh VALID/IDLE with zero errors and denies, followed by accepted private provisioning. Manual inspection identified missing decorative effects and hard-cut natural expiry. Host GCC/UBSan and Node oracle passed all 432 full-face samples (contour geometry, blush and glyph geometry/color/timing) plus all twelve long command paths, expiry, fresh admission, fades and immediate Stop. Windows .NET, real loopback WSS probe, ESP32 target link and actual LCD appearance are pending. No new flash or USB actions.

## H2.13 owner target build / expanded recovery | 2026-12-19

Owner Windows 163 .NET tests, 70 Node tests, real WSS including H213 negotiated 5 s window and Stop, typecheck/lint/build, 7 Xtensa objects (compiled, not executed), full target link PASS. Exact app 1174992 bytes, SHA256 83c7699d59c8edf804207ff1b473717f2f0bcc9763a1d29d9904336b2bf11a7c; descriptor ELF SHA256 b4c87f1fc224eed5c0a82f9f0771295903b22efbc418d0e6f486d5e81bfdbfa1 matches supplied ELF; image digest and ZIP integrity pass. Partition SHA unchanged. Candidate flash isolation not yet demonstrated. App extent expands by one 4096-byte sector to [0x510000,0x62f000); metadata remains [0xe000,0xf000). New read-only plan pins exact H212 VALID readback b568d637598c80dddfd21f7be74c19c89839916c39bbe867e796a7dd9100c845, preserves that extra sector and verifies full live flash before any deployment approval. Five synthetic tests pass. No device I/O or writes in source sync.

## H2.13 actual read-only preflight / trial installer | 2026-12-19

Owner offline preflight and actual 16 MiB H212 live readback PASS; all protected bytes match, expanded local recovery copies verified; H213-before-dpohf_iu, no writes, ROM loader active. Full H213 NEW 5f84a4e8d0aab3025ade7fae904803c76963d1445af9f9f73a284be893de7e70, PENDING a1803acc42930260d6be67186e09a6199378e1eb37a6c1959625790740a2789e, VALID 0fc921f0eee299764f6a57627073a39111d691797f0dd94a57910dbfd91f90c9. Six synthetic installer/observer checks pass. Only exact reviewed expanded OTA1 range and second metadata sector may be written after explicit authorization, full readback before boot. Passive observation records all twelve ACKs in a single fresh session, LCD reaction counts, observed disarm/mute and hardware READY, without sending any commands. Owner visual confirmation and separate acceptance still required. No forced reconnect exercise; H213 reconnect is not newly physically verified.

## H2.13 completed installation and acceptance | 2026-12-19

- Actual preflight and full staged 16 MiB comparison passed. Only OTA1 [0x510000,0x62f000) and second metadata sector [0xe000,0xf000) were written.
- Actual Studio operator observation: 12/12 applied poses, 4 LCD taps and 4 applied reactions, Host Stop and physical hold, READY at 174473 ms, zero errors and guard denies. One association/IP/TCP/TLS/WS/session, zero WSS failures. Owner explicitly confirmed hearts, tear, Zzz, thinking dots, all visual effects and smooth return look correct. No forced reconnect exercise.
- Exact observation canonical SHA256 0c27a772aca49b0a4169a9e06a2270ab906ebab160c4b4103934a279d972b2dd. Finalization checks matching stopped samples and exact PENDING; writes only metadata, then verifies exact VALID and fresh VALID/IDLE telemetry. Checkpoint installer verifies acceptance/readback and monitor receipts locally before recording this entry.
- Full VALID SHA256 0fc921f0eee299764f6a57627073a39111d691797f0dd94a57910dbfd91f90c9; new acceptance files on D:, legacy recovery on C: read-only. Four synthetic finalization checks passed, no automatic retry. H213 full unplug/power-cycle, reconnect and long soak not newly physically verified.
