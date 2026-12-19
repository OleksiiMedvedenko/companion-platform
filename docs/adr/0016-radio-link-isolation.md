# ADR-0016: Review radio isolation against the linked SDK before activation

- Date: 2026-12-18
- Status: Proposed implementation; deployment blocked
- Scope: H2.4, AC-002; no H3/H4 scope or H1 changes

## Evidence and decision

The installed Espressif Arduino core 4.0.0 / ESP32-S3 precompiled IDF v6.1.1-dirty / M5GFX 0.3.1 / compiler 15.2.0_20251204 built H1.2 RC. The H2.3 static archive report identifies automatic PHY NVS storage enabled, same-object calls from `esp_phy_load_cal_and_init` to calibration load/store, external NVS calls, NVS-to-partition and partition-to-raw flash references. It also finds HAVE_TIME but not HAVE_TIME_DATE in selected sdkconfig. Linker symbol presence does not establish safety.

Keep the proven toolchain. Compile a separate inert sketch that retains actual station start/stop/IP functions, explicit TLS date callback, bounded frame and JSON functions and the fixed-board renderer. The station uses official ESP-IDF Wi-Fi station APIs, initializes with `nvs_enable=false`, selects RAM storage before entering station mode and enforces a minimum WPA2-PSK auth threshold; no automatic reconnect or persistent provisioning. It has a single-owner, one-attempt lifecycle for review, not a production reconnect implementation. Deny NVS access and selected mutation APIs, partition write/erase and selected raw flash write/erase functions; no OTA confirmation. Match wrapper signatures against the installed headers. Reject any partition/build mismatch. No link root is called by setup/loop. Do not run this image physically.

The Mbed TLS callback checks supplied trusted UTC interval against each certificate's calendar validity, never clears existing verification flags, and sets required verification mode. The provisional 8-hour provision validity, 5-second maximum initial uncertainty and 1000 ppm drift allowance require physical/time-source review; no trusted time provisioning exists yet. Full CA, hostname, handshake, authorization and expiry negative cases must be tested before using WSS. The framing codec is original bounded RFC 6455 implementation, with no compression or binary messages. HTTP upgrade, fresh masks, socket timing, Stop preemption and actual renderer/ACK integration are still required.

## Consequences

The owner applies only the link-review patch and compiles locally; no USB or writes to the robot. Retain the ELF, map and compact review report, not any flashable .bin from this candidate. Inspect direct, indirect, same-object and ROM call paths before enabling radio. If isolation cannot be justified, build a separate SDK without automatic PHY NVS storage, with exact upstream revision and recovery review. Do not modify the working Arduino SDK. Factory OTA0 and installed OTA1 must remain untouched. Replacing OTA1 needs a new, explicit approval and recovery plan. Do not expose Host or Ollama to LAN.

H2.5 addendum: H2.4 real ELF matched uploaded SHA; unwrapped NVS i8/u16 symbols survived. Deny all integer setters and fail the new link review on any retained real guarded API symbol. Flash driver/ROM and OTA functionality remain; no complete runtime write proof. Link an actual bounded Mbed TLS/PSA WSS transport with private IP and fixed explicit DNS SAN, no startup call. This is a proposed transport identity and not provisioning approval. No TLS/session runtime evidence or physical authorization.

H2.6 addendum: H2.5 owner map cross-reference directly associates PHY/Wi-Fi/PSA ITS with denied NVS APIs, NVS/coredump/OTA with partition deny APIs; final ELF has no unwrapped guarded function symbols. Keep all guards and collect H2.6 references. This materially reduces known software paths but no runtime trial, low-level hardware isolation or flash restoration proof yet. H2.6 separates network worker and render/protocol owner, 4-slot each bounded SPSC queues and boot-local connection epochs, with independent TTL/Stop. Private LAN listener is optional exact RFC1918 config and still disabled by default; no live exposure in this increment. First controlled trial remains a distinct review and approval.
