# Historical status log through H2.8 preparation

Archived checkpoint history; do not execute historical instructions. See [current status](../STATUS.md) and [physical evidence](../H2-PHYSICAL-EVIDENCE.md).

# Engineering status

Last update: 2026-12-18 | Release: v0.1 Foundation + languages | Increment: I-006 (release gate open); active spike H2.7 controlled display trial preparation

## Active backlog

| ID | Task | Status | Exit criteria |
|---|---|---|---|
| AC-001 | Repository, toolchain and CI | Implemented | Release build passed on Windows; supported Node, lockfile, dependency review and CI evidence remain. |
| AC-002 | Versioned contracts | Partial | Local event/reaction contracts implemented; handshake, ACK, heartbeat, sequence and device lifecycle remain. |
| AC-003 | Behavior, ingress and arbitration | Partial | Bounded ingress, display policy, stop/mute and manual idle probe implemented; 12 HTTP smoke checks passed; real resource dispatch remains. |
| AC-004 | React simulator | Partial | Twelve-expression lab with blended motion and two skins; live state, event controls and command mapping implemented; dialogue UI accepted (9/9 manual checks); automated browser checks passed on Windows; manual accessibility review remains. |
| AC-005 | Multilingual fake dialog | Implemented (partial verification) | 12 dialogue smoke checks passed; localized Studio shell implemented; dialogue UI accepted; 117/117 xUnit passed; browser automation passed; dedicated dialogue proxy smoke output remains. |
| AC-006 | Test suite and gate evidence | Partial | Initial API smoke passed; I-003 application projects build; developer confirmed build-fix success; 39 earlier HTTP smoke checks, 117/117 xUnit, 50/50 web tests and 25 browser/Production PASS lines recorded; final release evidence remains. |

## Increment history

| Increment | Result |
|---|---|
| I-001 | Repository, initial contracts, reducer and HTTP simulation slice. |
| I-002 | Repository NuGet configuration; Windows host startup and head-touch smoke confirmed on 2026-12-13. Full xUnit results were not recorded at this increment. |
| I-003 | Bounded queue, control policy, command TTL, manual spontaneous behavior probe and test coverage. Domain, Application and Host built on Windows; test compilation reported 20 xUnit1051 errors. |
| I-003.1 | Pass the test cancellation token at all 20 reported call sites; developer confirmed the correction worked on 2026-12-14; exact test summary and smoke output not supplied. |
| I-003.2 | Link upstream candidates to existing roadmap tasks and record evaluation checkpoints; documentation only. |
| I-004 | Fake provider, language routing, personality settings, chat endpoint, output policy and tests. Developer supplied passing I-003 and I-004 smoke output (12 checks each). |
| I-005.1 | Developer confirmed npm install, lint, 8/8 tests, Vite build and browser startup on 2026-12-14. Node 26 ran outside the supported engine range; host was offline during preview. |
| I-005.2 | Expressive Face renderer, dot matrix, animated emotion markers, randomized micro-motion, retry backoff. 17/17 pure tests and isolated browser renderer checks passed; full frontend acceptance pending. |
| I-005.3 | Audio-driven speech preview, hollow mouth, glass tear and impact rings, Dot Matrix default and formatting convention. 23/23 logic tests passed; full frontend acceptance pending. |
| I-005.3.1 | Developer review identified repetitive mouth motion, artificial soft tears and unsuitable synthetic voice. Added bounded articulation and optical tear refinement; voice shortlist recorded. 27/27 logic tests passed. |
| I-005.4 | Live/Local Lab separation, versioned event client, current-state confirmation, TTL/generation handling, stop preemption and local hold, exact development origins. 38/38 logic tests passed; developer supplied 15/15 proxy smoke checks and reported manual UI acceptance, except positive idle reaction not observed. Release and full npm summaries remain open. AI extension and remaining speech design debt documented. |
| I-005.4.1 | Record passing proxy smoke checks and developer manual review; clarify idle eligibility and capture repeated-touch personality backlog. Documentation only. |
| I-005.5 | Multilingual text UI, bounded session transcript, validated continuity, cancellation, read-only host personality and per-turn options. 49/49 web logic tests passed; developer reported 9/9 manual acceptance on 2026-12-14 (including offline Clear Session); exact build and proxy smoke logs remain open. |
| I-005.6 | Persistent idle receipt classification, narrow-layout and focus improvements, automated browser/Production isolation runner and CI. 50/50 web logic tests passed; full verification pending. |
| I-005.6.1 | Windows Release build and all 117 xUnit cases passed. Browser startup and personality passed; idle diagnostic assertion failed. Add preview build marker and correlated API/receipt diagnostics. Full browser gate subsequently passed. |
| I-006 | Local Release build, full web checks and browser/Production runner verified; release review in progress. |

## Current decisions

- Normal events use a bounded FIFO with 64 pending slots and a two-second queue age. Control events bypass normal admission and share the state lock. Stop/resume invalidate earlier generations; mute permits reactive display only. These are local simulation policies, not physical resource guarantees.
- Cooldowns prevent excessive reactions; they never schedule output. The manual idle probe uses an injected random sample and boredom-dependent probability. Full context, autonomous evaluation and expression variety remain AC-031/032. See ADR-0005 and ADR-0006.
- State, replay cache and commands are process-local. No persistence, device pairing, audio, physical motion or remote access yet. Opt-in local Ollama is implemented (A1). Development routes remain loopback-only.

- I-004 dialogue uses client-owned locale continuity, one in-flight turn, no private history and no device output. Real providers remain AC-022/023, with the narrow A1 spike implemented. See ADR-0007.

- Studio uses a separate expression lab, not a second behavior engine. Live mode polls actual state and displays only confirmed, correlated, time-limited commands. Frontend-local emotions beyond neutral/happy are not device contract values; see ADR-0008.

- I-005.2 uses a shared pose model with Canvas 2D soft/round-dot styles; no backend changes or new dependencies. Face refinement precedes layout based on the design review. See ADR-0009.

- I-005.4: browser sends existing v1 simulator events; it does not calculate authoritative mood or invent a command. Only responses to its own correlated events can produce transient reactions. Stop/mute remain host-owned; local hold is a presentation safeguard, not a physical stop. See ADR-0011.
- FACE-001: mouth shape/angle still feels fish-like in developer review. Deferred to AC-024 with REF-019/020; no new face-only increment.
- AI-001–008: hardware profile and future Ollama/Claude routing, resources, model lifecycle, benchmark, fallback, Intelligence Center and privacy documented in AI-ARCHITECTURE.md. A1 is the narrow opt-in local provider; broader AI work remains deferred.

- BEH-001: repeated rapid petting should occasionally trigger a playful, mildly sarcastic boundary reaction, not just silent cooldown suppression. Deferred to AC-031/032 (v0.4); see ROADMAP.md.
- Manual idle checks are diagnostic probes, not autonomous scheduling. Developer observed both Suppressed and Applied without visible reaction. This is compatible with an eligible unsuccessful roll; the receipt alone cannot establish whether a command was emitted. Positive live idle animation remains unobserved. I-005.6 now preserves the command admission outcome in the localized receipt; this does not change policy or prove a frame was rendered.

## Next steps

1. Review and commit the quality checkpoint and this evidence update.
2. Record the supported Node 24 LTS clean install, lockfile and dependency audit; verify both synthetic WAV fixtures are tracked. Repeat the web checks and integration runner on supported Node or collect equivalent CI evidence.
3. Record I-005.5 proxy smoke output and complete the remaining manual accessibility/presentation checks in QUALITY-GATE.md.
4. Review the three GitHub Actions workflows on the candidate commit. Tag v0.1.0 only after the release gate is complete.
5. Keep FACE-001, BEH-001 and AI-001–008 in their existing milestones. BEH-002 receipt diagnostics are verified for immediate suppression; positive live idle animation remains unobserved, while deterministic xUnit coverage has passed.

The preceding I-006 release-review steps remain open. The owner-approved hardware/local-AI spike below has since advanced. No release tag or real voice integration is claimed.

## Historical spike (2026-12-16)

ADR-0013 remains in force. A1 owner-side manual and regression verification passed: 142/142 xUnit, 30/30 explicit-locale real requests, 3/3 unavailable fallback, 3/3 cold/following turns, 25 browser/Production PASS lines; owner reports frontend build passed. Dedicated post-A1 lint log remains unavailable. See [A1 evidence](../A1-LOCAL-AI.md).

H1 Guard built and first physical boot succeeded; owner reported LCD graphics, blinking and some LCD gesture response. Serial reported uptime 226548 ms and free PSRAM 8230096 bytes. OTA1 was not confirmed and a USB reset returned to factory OTA0; saved metadata reads seq=1 VALID, seq=2 ABORTED. H0/H1 acceptance remains OPEN, including full post-boot Flash audit, cold boots, LCD repeatability and motor isolation. No head touch or hearts port yet. H2 contract not frozen; no transport or A2 physical output. See [H1 evidence](../H1-PHYSICAL-EVIDENCE.md) and [verification](../VERIFICATION.md).

## Current checkpoint (2026-12-18)

A1 remains the accepted local AI baseline. H1.2 RC is installed and survived a confirmed warm restart. The previous rollback entry is historical. See [physical evidence](../H1-PHYSICAL-EVIDENCE.md) and [verification](../VERIFICATION.md). Keep cold boot, recovery, isolation and physical soak evidence open.

Next task H2.1 / AC-002 is joint firmware, Host and existing Studio contract review. The [display draft](../../contracts/device/v1/README.md) is offline only. Complete handshake, control, trusted timing, pairing and fixture review before freeze. No WSS listener or physical command dispatch. A2, motion and audio stay deferred.

## 2026-12-18 | Local voice audition and H2.1 offline review

Owner confirmed the 34-file H1.2 source sync. Added an opt-in PC guest reply preview, local development launcher, passive H1 monitor and lifecycle test model. No LAN exposure, hardware updates or physical AI dispatch. Pending Windows audition and physical observation. Next H2 decision is pairing, clock and control lifecycle before transport. H3 requires actual body controller isolation, position feedback, limits, calibration preservation and emergency stop tests before commanded motion. H4 requires a reviewed audio path.

2026-12-18 | Ten VALID serial samples, zero admitted LCD events, minimum free heap 344656 bytes. The owner interacted with Studio. The run is inconclusive for physical touch. Live Simulation uses Host simulation and Expression Lab is local. No physical dispatch in H1.2 RC. Added a combined source update and observation entry point. Oleksa is a provisional PC voice candidate, pending pace review.

## H2.1a | 2026-12-18

Owner's short H1 monitor: 5 VALID/PASS samples, 4 admitted physical LCD taps, minimum free heap 344656 bytes. Oleksa audition B selected provisionally. H1 firmware untouched. Offline display gate and host preparation candidate added; existing Studio fixture, native geometry and lifecycle model checks pass. .NET probe execution pending owner toolchain (SDK not available in this workspace). H2 remains unfrozen; next slice is the heartbeat/control/session schema and authenticated mock transport after review. No LAN listener, camera, motors or device audio.

## H2.1b | 2026-12-18

Owner H2.1a sync passed: 17/17 source files, Studio mapping, six lifecycle tests and .NET 10 Domain/Application/Host/DeviceProbe Release build in 7.6 s; 10 assertions and serialized shared display fixture equal. No device access. H2.1b adds complete candidate wire schema, revision hash, strict Host inbound codec/sequence helper, typed native session gate and real loopback TLS WSS mock. C++ and schema/mock verification passed (see VERIFICATION). New .NET inbound probe pending owner SDK. H1 unchanged; no physical gateway, radio or firmware deployment. Review candidate/volatile provisioning and pinned SDK NVS/TLS/WebSocket inventory before freeze and dedicated transport integration. No physical voice/motion yet.

## H2.2 | 2026-12-18

Owner H2.1b source sync passed 22 files, .NET Release build in 6.1 s, 6 valid inbound, 12 negatives and direction/auth/hash/sequence checks. Revision `811056551580` verified. Installed core header inspection confirms RAM Wi-Fi storage path but actual SDK layout/PHY config not yet found. H2.2 adds real opt-in loopback Host WSS gateway with separate local operator credential, explicit arm, heartbeat, bounded session/command state, actual Application greeting, correlated ACK and Studio Stop policy. No LAN listener, no real device access. Candidate schema/native/mock regression passed here; new .NET compiled integration evidence pending owner's probe. ADR-0015. Next: review probe/SDK inventory and select verified firmware WSS/TLS path; no flash authorization. Oleksa B remains provisional and H3/H4 separately gated.

## H2.3 | 2026-12-18

Owner H2.2 PASS: 18 source files, .NET build in 6.5 s, actual loopback gateway auth/route/TLS and Application/Studio Stop/ACK/reconnect probe passed. Selected DIO/QSPI SDK inventory found PHY calibration storage and Wi-Fi NVS flags enabled, no ESP WebSocket client header. This blocks real radio activation until write isolation is demonstrated or a separately configured SDK is selected. H2.3 adds bounded actual C++ device JSON codec and presentation-session adapter, real loopback WSS mock x2 using native JSON encode/decode, and strictly offline Xtensa object/static archive review. Native tests PASS, owner cross-compiler/static report pending. H1.2 RC, factory image, React, Host and reviewed contract bytes unchanged. No physical Wi-Fi, voice, motion or deployment approval.

## H2.4 | 2026-12-18

Owner H2.3 PASS: 14/14 source files and a 57,980-byte Xtensa object using compiler 15.2.0_20251204. The supplied archive relocation report confirms PHY load/store calls within the same object and external NVS calls. RAM-only station configuration alone is insufficient. H2.4 implements an isolated link-review sketch with station initialization/teardown, NVS/partition/raw flash deny wrappers, bounded RFC 6455 text/control framing and a fail-closed Mbed TLS date callback using a provisioned time interval. No radio, TLS, WSS or OTA confirmation call is reachable from its sketch loop. Installed H1.2 RC, Host, React and contract revision unchanged. Native policies tested; exact SDK full-link owner test pending. See ADR-0016. No physical deployment.

## H2.5 | 2026-12-18

Owner H2.4 full link PASS: 1,051,487 bytes program, 48,576 bytes static RAM; binary 1,051,632 bytes; ELF SHA256 5d1f274f9631a3b6eff5541d9cbf527e04587bb475d8d2e42a3599c208608b7f independently matched uploaded ELF. Partition hash unchanged. Readelf confirms real nvs_set_i8 and nvs_set_u16 survived H2.4, while ordinary unwrapped partition write/erase and esp_flash_write/erase symbols were absent. Lower-level flash driver and OTA functions still linked; symbol absence is not a proof of runtime isolation. H2.5 extends deny wrappers to every integer setter and rejects retained unwrapped guarded APIs, links actual Mbed TLS/PSA socket + HTTP Upgrade + WebSocket channel. No startup path uses it. No device, LAN listener, credential, TLS handshake or physical display dispatch tested. Native HTTP Upgrade test PASS; Windows target link pending.

## H2.6 | 2026-12-18

Owner H2.5: full target link PASS, 1,146,707 program bytes, 63,712 static RAM bytes; ELF SHA256 1eea13a83a25811baf7752cdc9ea2ad673e248bf650715f339831463053e2861 verified from uploaded ELF. Partition table unchanged. Actual linked map cross-reference associates denied nvs_open/set_blob with PHY, Wi-Fi and PSA ITS; nvs_set_u32 with PHY; partition_write with NVS, OTA and coredump code. No unwrapped guarded write/NVS API symbols remain in the ELF. Low-level flash/ROM paths and real runtime behavior remain unverified.

H2.6 integrates C++ DevicePipe and DevicePump with the actual protocol and fixed-board renderer, independent network task, bounded epoch-tagged queues, local TTL clear, ACK after draw submission, LCD-only diagnostics and bounded reconnect. The target review sketch has no active provisioning/start path. Local C++ pump tests and real loopback TLS WSS mock x2 passed. Backend accepts an explicitly configured private IPv4 gateway address but defaults off/loopback; no development or Ollama exposure. Optional offline private identity generator tested in memory; no credentials generated for the owner, no LAN listener started. New Windows target and .NET loopback regression pending. Next: review target link, volatile USB provisioning and first controlled physical trial with a new explicit approval and preserved H1 rollback image.

H2.6a: H2.6 owner target build stopped on the `pipe`/POSIX function name collision. Installer rollback reported successful. Fixed identifier in NetworkWorker only, syntax reproduction/regression passed using mocked SDK declarations. Reissue complete H2.6 update against rolled-back H2.5 source; no new feature scope, no physical access. H26 report and Host probe pending.

## H2.7 | 2026-12-18

Owner H2.6a target link and two Xtensa objects PASS: program 1,159,279 bytes, static RAM 94,640 bytes, app 1,159,424 bytes. Uploaded ELF SHA256 5270caff9449c66f2ada9ebbe54aca7bd195050c6ddc7c92838d338801b97ea2 independently verified. No unwrapped guarded NVS/partition/raw flash APIs retained; PHY/Wi-Fi/PSA and partition writer references verified in linked map. This does not establish all low-level paths. The actual .NET loopback probe passed private IPv4 validation, isolated routes, auth, untrusted certificate rejection, heartbeat, arm/disarm ACK, Application command, LCD telemetry, Stop, fresh reconnect, malformed/oversize close. No physical Wi-Fi yet.

H2.7 adds a distinct pending-OTA-only trial with physical LCD consent, bounded volatile USB provisioning and 10-minute stop, never validates OTA or enables motors, camera, RGB or audio. A local app-only compile and exact live H1 recovery snapshot are the next owner action. Native packet cross-language test, synthetic flash comparison and mocked SDK syntax checks passed; target compilation and physical runtime not yet verified. No flash writes in the H2.7 source updater. Review the H27 reports before authorizing a first physical trial. Restore H1 after the trial; no new behavior engine or LAN development endpoints.

### H2.7 trial preparation evidence and proposed deployment

Owner H2.7 target build passed (program 1,165,059 B; static RAM 99,280 B; app 1,165,216 B). Uploaded ELF b6338f85bc0be00a2d09637113f0e684a2dc68cb6bb0ba6becbcf58b62df4202 and app 5b71f4ebd40d580d5f54b9410bd6a1106ed2c880d6fb42adeeec474ccde65c1f independently match report and read-only preflight. Preflight captured full H1, both VALID records, security disabled as expected, exact protected regions match. First attempt failed because COM3 was absent; transactional sync rolled back, owner reapplied source only and read successfully, no rebuild or flash writes. Live recovery snapshot SHA256 83258d34cf80c1233e2fcd3b4a2267161b6d482147d2b8b7bb8466aa7a23211e. Linked NVS/partition guards still present; no claim of absolute low-level isolation. Prepared exact-byte installer and recovery; four synthetic tests passed without hardware. Owner must authorize both scoped writes and choose private LAN interface before activation.

### H2.7 first physical trial — installed, USB provisioning rejected

Owner selected a home network with the Windows Public profile intentionally unchanged. Generated local-only pairing, started actual Host on 127.0.0.1:5080 and 192.168.1.45:5081; a program/interface/local-address/port/subnet-scoped Public firewall rule KoKo-Gateway-5081 was explicitly created. No router/VPN changes. Device installed with exact allowed sector writes and full flash verification; display booted and physical LCD hold granted USB provisioning. Provisioning failed with H27 STOPPED. Subsequent serial observation of 5 samples: state=3, net=IDLE, error=0, guard_denies=0, heap=264336, PSRAM=8230096, uptime 440872–448966 ms. The network worker did not report startup. No physical Wi-Fi/TLS/ACK test reached. No evidence that cable or Wi-Fi password caused failure; full-frame USB queue overflow is a plausible hypothesis, not established on this SDK. Current trial stops permanently. Add PC-side bounded 32-byte pacing and one exact-metadata-only retry option; no app rebuild. Six synthetic flash and two PC pacing tests pass. Retry needs specific owner approval and protected-flash comparison; if it fails, restore H1 and add redacted failure-reason diagnostics before further trial.

## H2.8 | 2026-12-18

H27 retry: owner authorized exact metadata-only retry, full pre/post staging comparison passed. Only 4096 bytes at 0xe000 written; paced 512-byte USB provision accepted, which resolves the first observed provisioning symptom (queue overflow hypothesis not definitively proven). Dedicated Host operator status returned connected=false. Stable H27 telemetry after network attempts: state=2, net=STOPPED, error=0, guard_denies=0, heap=250692, PSRAM=8229840, uptime 112808–122859 ms. Startup of the worker is established; IP/TCP/TLS/WS stage and root cause are unknown. Owner instructed to restore H1 using authorized exact recovery before further deployment. Do not retry H27 again.

H28 proposed diagnostic-only firmware: preserve RAM credential handling, pending-OTA-only guard and fixed display, existing wire/auth/time/TTL policies. Record association and DHCP events, station disconnect reason, start/reconnect/stop codes, attempt counts, TCP/TLS/WS successes and exact last failure stage/code/verification flags without secrets. Reuse pacing and explicit LCD grant. No hardware writes or new endpoint in the source/build patch. Native diagnostic test and existing pump/pacing/deployment regression PASS; actual target compilation and physical evidence pending. No new module or AI/actuator work until H2 connects.

### H2.8 | 2026-12-19: LAN blocker resolved and deployment review

H27 recovery passed byte-for-byte against the reviewed 16 MiB H1 snapshot; physical H1 blinking and LCD touch confirmed after restoration. The active device is H1.2 RC. Network troubleshooting confirmed four phone SYNs reached the PC Wi-Fi NIC, then four TCPIP `INET: accept inspection` drops. WFP reported 21 drops by the same `TCP Query User` block filter for the exact Host executable (filter 106939 at capture time). The owner had dismissed the Windows prompt. The single matching local automatically generated TCP block rule was disabled; the scoped `KoKo-Gateway-5081` allow rule, Windows Public profile, default inbound block, firewall, router and VPN policy were retained. Phone reached the expected HTTP 400 Invalid Hostname on both 5 GHz and 2.4 GHz; this demonstrates LAN HTTP reachability, not device certificate, authorization, WSS or ACK success. No permissive hostname or trust change.

H28 owner build PASS: 1,167,351 program bytes, 99,360 static RAM bytes; exact app 1,167,504 bytes, SHA256 ddd3a48cca8b65a50d0dd62e95d749713bbd5db4250964f4aaacce86822cbad5; actual ELF SHA256 fdc7d32bf18b00dad69d7427451b955818184854b842f88628dbd70c2cd1ec9f. App image checksum/hash, embedded ELF hash and uploaded ELF/report cross-check PASS; partition hash unchanged. H28 sector extent [0x510000,0x62e000), metadata [0xe000,0xf000). Actual ELF retains 26 guarded wrappers and no corresponding real guarded API function symbols; core OTA validation symbol retained, existing `verifyRollbackLater` override and guarded runtime PENDING check retained. No absolute isolation claim. Two Xtensa test objects linked, not executed. Separate H28 installer pins these artifacts, reuses only the exact restored H1 recovery snapshot after full live comparison, and refuses an active H27 journal. Six H28 synthetic tests, six H27 and two pacing tests PASS. No build repetition, USB or write in this source update. Next: owner approval for single H28 trial, volatile provision, WSS/display ACK, interruption/Stop and byte-for-byte recovery; no H3/H4.

### H2.8 physical first boot — authenticated transport reached

Owner approved installation and later H1 recovery. Exact 16 MiB H1 baseline and staged readback PASS. Wrote 1,171,456 aligned OTA1 bytes and 4,096 metadata bytes only. Paced 511-byte packet accepted. Operator subsequently reported disconnected; five H28 samples spanning uptime 144932–153029 ms were `state=3 net=STOPPED error=0 guard_denies=0`, radio attempts=1/assoc=1/ip=1/disconnects=0/ip_timeouts=0, WSS tcp=1/tls=1/ws=1/sessions=1/failures=0/stage=OPEN/code=0/flags=0. Verified Host bearer gate occurs before upgrade. Wi-Fi/DHCP/TCP/TLS/authorized WSS upgrade succeeded; hello/welcome, application session/ACK not established from this evidence. State 3 is local trial stop; runtime was below 10-minute deadline and provision accepted, consistent with another sustained LCD hold. Owner says possibly held it after provision, not proven. No further hold after initial two-second grant; use only brief taps. One additional same-image metadata-only retry proposed; no app or SDK change. Full live post-trial comparison with all non-metadata bytes fixed and PENDING/ABORTED record required before 4 KiB write; marker prevents repeated retry. Separate explicit consent required. Restore H1 after retry or on inconclusive evidence. No H3/H4.

H28 retry provisioning interrupted locally before serial open by non-ASCII passphrase validation (UnicodeEncodeError). No packet sent by that invocation. Owner requested persistent local convenience; add opt-in Windows user-bound DPAPI Wi-Fi profile outside repository, retain volatile device credentials and physical grant. No additional flash or boot authorized. Six PC tests PASS (including mocked DPAPI/path/redaction/ASCII); real DPAPI read must be tested on owner Windows. Proceed only if H28 remains LOCKED.
