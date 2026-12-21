# Upstream reference review

## H3 hardware review — 2026-12-21

| Reference | Revision and license | Decision |
|---|---|---|
| REF-003 — [M5Stack firmware](https://github.com/m5stack/StackChan/tree/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware) | `1f49cfe8a7e77130f996eaeeeef251fe644f9d7e`, MIT firmware license; bundled drivers have separate notices. | Adapt interface concepts for touch and camera; defer driver import and motion. Review exact third-party notices before reuse. |
| REF-004 — [StackChan BSP](https://github.com/m5stack/StackChan-BSP/tree/e2f3b02dbe7f28e26a02adc72bef3aa2c545e4a0) | `e2f3b02dbe7f28e26a02adc72bef3aa2c545e4a0`, MIT; Arduino package. | Reference only. Its `begin()` enables servo power, so it is unsuitable for the read-only path. |
| REF-032 — [OpenAI live StackChan example](https://github.com/openai/openai-live-esp32/tree/a5c9e253c2a53b7d1913b81b1c4c6606f1178eef/examples/stackchan) | `a5c9e253c2a53b7d1913b81b1c4c6606f1178eef`, Apache-2.0 repository with third-party notices. ESP-IDF 5.5.6 example. | Reference only. Motion bounds and power handling are specific to its implementation; cloud and SDK integration deferred. |

No source or dependencies imported. Compatibility with the current Arduino SDK
and actual board is unverified. See [H3 review](H3-HARDWARE-REVIEW.md).

Last reviewed: 2026-12-14 | Increment: I-005.2

Review existing implementations before introducing new abstractions or device-specific features. Keep the local .NET host and roadmap as the architectural baseline. This review identifies reference candidates; it does not adopt external code or dependencies.

| ID / reference | Observed design | Roadmap application |
|---|---|---|
| REF-001 — [Microsoft: hosted services and queued tasks](https://learn.microsoft.com/en-us/aspnet/core/fundamentals/host/hosted-services?view=aspnetcore-10.0) | Bounded channels, hosted workers and cancellation. | AC-003/006: compare shutdown, admission and cancellation semantics with the existing queue. |
| REF-002 — [xUnit1051](https://xunit.net/xunit.analyzers/rules/xUnit1051) | Propagate the active test cancellation token. | AC-006: retain analyzer enforcement and pass tokens in new tests. |
| REF-003 — [M5Stack StackChan](https://github.com/m5stack/StackChan) / [idle behavior issue #47](https://github.com/m5stack/StackChan/issues/47) | Random idle head movement during standby; configurable enablement, cadence and intensity discussed upstream. Firmware has a [separate license](https://github.com/m5stack/StackChan/blob/main/firmware/LICENSE). | v0.2 hardware spike and AC-031/032: investigate safe local movement, variable intervals, user controls and coordination with the host. Do not copy upstream timing constants or assume board compatibility. |
| REF-004 — [StackChan BSP](https://github.com/m5stack/StackChan-BSP) | Arduino board support. | v0.2: evaluate board drivers against the selected firmware SDK; do not assume interchangeability with ESP-IDF. |
| REF-005 — [Stackchan: Alive](https://github.com/RobVanProd/stackchan_alive) | Procedural expressions, blinking, gaze and local companion bridge; repository lists Apache-2.0. | AC-004 and AC-031/032: study expression layering, idle variety and offline behavior. Treat upstream hardware evidence as specific to its tested revision. |
| REF-006 — [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32) / [WebSocket protocol](https://github.com/78/xiaozhi-esp32/blob/main/docs/websocket.md) | JSON control and binary audio frames, session state and voice transport; repository declares MIT. | v0.2/v0.3: compare handshake, audio framing, reconnect and cancellation. Our contracts remain authoritative unless an ADR approves a change. |
| REF-007 — [StackChan local tracking discussion #70](https://github.com/m5stack/StackChan/issues/70) / [StackChan Local](https://github.com/xuruiray/stackchan-local) | Community experiment in local face tracking and coexistence with other device workloads. | AC-014/044: inspect compatibility, resource contention, tracking quality and consent requirements. License and revision review required before reuse. |

## Evaluation notes

### REF-003 — Official firmware

- Idle movement: [issue #47](https://github.com/m5stack/StackChan/issues/47), [issue #95](https://github.com/m5stack/StackChan/issues/95). Review the enablement, cadence, intensity and pause controls. Issue reports are observations, not proof of behavior on our device.
- Keep small idle motions separate from higher-level proactive dialogue. Do not copy fixed timing values; evaluate variable intervals and context-dependent eligibility.
- Hardware: record servo range, stop/disconnect behavior and measured resource use before selecting a driver or firmware base.

### REF-005 — Stackchan: Alive

- [Persona authoring](https://github.com/RobVanProd/stackchan_alive/blob/main/docs/CREATING_PERSONAS.md): study shareable character configuration and separation of presentation from behavior.
- [Bridge protocol](https://github.com/RobVanProd/stackchan_alive/blob/main/docs/BRIDGE_PROTOCOL.md): compare semantic gestures and host/device responsibilities.
- [Arrival-day runbook](https://github.com/RobVanProd/stackchan_alive/blob/main/docs/ARRIVAL_DAY_RUNBOOK.md): review staged hardware verification and motion safeguards.
- For AC-004, evaluate procedural expression layering, blinking, gaze and breathing. For AC-031/032, evaluate recent-reaction suppression and weighted no-action decisions. Preserve deterministic safety controls and accessible reduced-motion settings.

### REF-006 — XiaoZhi ESP32

- Review the documented WebSocket control/audio split, session negotiation and playback interruption. Evaluate binary audio framing against our media spike; do not assume Opus or its protocol is required.
- [MIT license](https://github.com/78/xiaozhi-esp32/blob/main/LICENSE). Review the exact files and dependencies before any import.

## Adoption rules

Before importing code, pin a commit or release, inspect the license for the exact files and assets, review dependencies and notices, and add attribution. Verify protocol and board compatibility with a focused spike. Prefer a small adapter or an independently implemented pattern over a fork of the entire system. Track upstream changes only when they address a concrete roadmap need.

## Adoption ledger

| ID | Status | Next review |
|---|---|---|
| REF-001 | Reference only | AC-003/006 verification |
| REF-002 | Pattern applied; no code imported | AC-006 |
| REF-003 / REF-004 | Candidate | AC-010/011 hardware spike |
| REF-005 | Adapted persona separation; no code imported | AC-004 simulator and AC-031/033 |
| REF-008 | Reference only; SDK integration deferred | AC-022/023 |
| REF-009 | Startup validation pattern adapted | AC-031/033 |
| REF-006 | Candidate | AC-012/014 and v0.3 voice |
| REF-007 | Candidate | AC-014/044 |

For each adopted component, record the upstream URL, exact commit/release, selected files or design pattern, license/notice obligations, rationale, compatibility checks, test evidence and maintenance owner. Candidate status does not authorize an import. No external code, assets or packages have been added by this documentation increment. Links to moving branches are research pointers, not dependency pins.


## I-004 — Dialogue boundary review

- REF-005: [Persona authoring](https://github.com/RobVanProd/stackchan_alive/blob/main/docs/CREATING_PERSONAS.md) describes character packs with traits, prompt rules, speech limits and memory policy. **Adapt** the separation of character data from the provider. Keep our typed JSON settings, independent language routing and host-owned controls. No upstream files or assets imported; no revision pin required for this design-only reference. Review expression rendering again at AC-004.
- REF-008: [Microsoft.Extensions.AI](https://learn.microsoft.com/en-us/dotnet/ai/ichatclient) and [library overview](https://learn.microsoft.com/dotnet/ai/microsoft-extensions-ai). **Defer** package integration: the IChatClient abstraction is relevant for real-provider adapters, but the small local IAiProvider port already meets AC-005. Reassess streaming, structured output, cancellation and adapter dependencies at AC-022/023.
- REF-009: [ASP.NET Core options pattern](https://learn.microsoft.com/en-us/aspnet/core/fundamentals/configuration/options?view=aspnetcore-10.0). **Adapt** startup configuration validation. The Development host binds a single immutable personality snapshot and rejects invalid settings at startup; runtime changes are deferred.


## I-005.1 — Procedural face and browser foundation

- REF-005: [Stackchan: Alive README](https://github.com/RobVanProd/stackchan_alive/blob/main/README.md) describes procedural expressions, blinking, gaze and speech-reactive mouth motion. **Adapt** layered pose/idle rendering as a design pattern; original SVG geometry, no source or assets copied. Revisit expression blending and firmware performance at AC-004 and v0.2. The developer's reference images inform the blue soft-eye style; see FACE-DESIGN.md.
- REF-010: [Vite server options](https://vite.dev/config/server-options) and [getting started](https://vite.dev/guide/). **Integrate** Vite as the local frontend toolchain and use its loopback proxy to preserve host isolation. Resolve and review package versions with the npm lockfile before merging; no code copied from examples.
- REF-011: [React effect lifecycle](https://react.dev/reference/react/useEffect). **Adapt** independent effects and symmetric cleanup for timers, media preference listeners and cancellable polling. Verify lifecycle behavior in component/browser tests in I-005.6.

## I-005.2 — Expressive face review

- REF-005: [Stackchan: Alive](https://github.com/RobVanProd/stackchan_alive/blob/main/README.md) documents layered procedural expressions, breathing, saccades, blinking and speech-driven mouth motion. **Adapt** the separation of a pose, idle animation and emotion effects; use original cubic contours and independent Canvas drawing. Defer speech-driven layers and device-specific optimization. No source or assets imported.
- REF-012: [MDN reduced-motion preference](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/At-rules/%40media/prefers-reduced-motion). **Adapt** the accessibility policy: stop the browser animation loop when motion is disabled or reduced motion is requested; keep a readable static face.
- The developer's visual references guide the separate LED dot style, cartoon anger mark, animated tear, hearts and sleep/surprise glyphs. Do not copy proprietary assets.

## I-005.3 — Speech presentation

- REF-005: [Stackchan: Alive](https://github.com/RobVanProd/stackchan_alive/blob/main/README.md) and [bridge protocol](https://github.com/RobVanProd/stackchan_alive/blob/main/docs/BRIDGE_PROTOCOL.md). **Adapt** speech-reactive presentation separated from the expression layer; defer device audio framing to AC-014/024. No source or assets copied.
- REF-013: [MDN AnalyserNode](https://developer.mozilla.org/en-US/docs/Web/API/AnalyserNode) and [getFloatTimeDomainData](https://developer.mozilla.org/en-US/docs/Web/API/AnalyserNode/getFloatTimeDomainData). **Integrate** the native browser waveform API for the local preview. No library dependency. Review streaming, media clocks and provider timing during AC-020/021/024.
- Original synthetic speech fixtures generated with eSpeak 1.48.15; see `src/Companion.Web/src/assets/speech/README.md` for text and regeneration. The engine is not bundled or adopted as the product voice.

## I-005.3.1 — Neural voice candidate review

- REF-014: [OHF-Voice/piper1-gpl](https://github.com/OHF-Voice/piper1-gpl), [voice catalog](https://github.com/OHF-Voice/piper1-gpl/blob/main/docs/VOICES.md), [licensing](https://github.com/OHF-Voice/piper1-gpl/blob/main/docs/LICENSING.md). **Defer integration; prioritize audition**. Maintained successor to archived rhasspy/piper, GPL-3.0-or-later engine; assess model and training-data rights separately.
- REF-015: [Ukrainian Piper voices discussion](https://github.com/OHF-Voice/piper1-gpl/discussions/212) and [samples](https://rhasspy.github.io/piper-samples/). **Defer**. Tetiana, Mykyta and Oleksa high models were announced on 2026-05-13 and reported added on 2026-05-15. Author reports Apache-2.0 models; verify exact model cards and corpus terms before reuse.
- REF-016: [robinhad/ukrainian-tts](https://github.com/robinhad/ukrainian-tts) and [egorsmkv/tts_uk](https://github.com/egorsmkv/tts_uk). **Defer** as dedicated Ukrainian neural TTS candidates.
- REF-017: [idiap/coqui-ai-TTS](https://github.com/idiap/coqui-ai-TTS), [XTTS-v2 model card](https://huggingface.co/coqui/XTTS-v2). **Defer**; PL and EN are supported, Ukrainian is absent from the model's declared 17 languages. Separate model license review required.
- REF-018: [Azure Speech language support](https://learn.microsoft.com/en-us/azure/ai-services/speech-service/language-support?tabs=tts) and [ElevenLabs models](https://elevenlabs.io/docs/overview/models/). **Defer**; optional opt-in quality benchmarks for all three locales, not local-first defaults. Azure lists viseme IDs for Polish and Ukrainian.

All references map to AC-020/021/024 (v0.3). No upstream code, recordings, models, packages or service credentials added. Review date 2026-12-14. See VOICE-EVALUATION.md for the audition protocol and decision criteria.

## I-005.4 — Live output and future intelligence research

- REF-019: [Rhubarb Lip Sync](https://github.com/DanielSWolf/rhubarb-lip-sync). **Defer** to FACE-001 / AC-024. Six basic and three extended mouth shapes, offline timing cues, phonetic recognizer for non-English audio; evaluate UK/PL/EN accuracy and license before adoption.
- REF-020: [StackChan MCP gateway](https://github.com/kisaragi-mochi/stackchan-mcp/blob/main/gateway/README.md) and [expression/lip-sync interaction issue](https://github.com/kisaragi-mochi/stackchan-mcp/issues/296). **Defer** to AC-014/024; documented mouth sequence steps are an architectural reference, not a verified K151 API for our system.
- REF-021: [Ollama hardware](https://docs.ollama.com/gpu), [running models](https://docs.ollama.com/api/ps), [generate](https://docs.ollama.com/api/generate), [pull](https://docs.ollama.com/api/pull), [context length](https://github.com/ollama/ollama/blob/main/docs/context-length.mdx). **Defer** to AI-001–008 / AC-022/023/045. Use existing runtime/model management API after version, license and capacity verification. No external runtime installed.
- REF-010/011: **Adapt** existing Vite loopback proxy and lifecycle cleanup. Use exact Development-only Studio origins, no CORS wildcard or origin rewriting; validate response identity and expire commands before presentation. See ADR-0011.

Review date: 2026-12-14. No upstream source, models, packages or media imported.

## I-005.5 — Dialogue UI

- REF-005/008/009: **Adapt** existing separation of persona configuration, application-owned dialogue and presentation. No new provider or persona pack.
- REF-011: [React effect lifecycle](https://react.dev/reference/react/useEffect). **Adapt** cleanup and discard late results; keep network orchestration in a separate testable session.
- REF-022: [ASP.NET Core Minimal APIs (.NET 10)](https://learn.microsoft.com/en-us/aspnet/core/fundamentals/minimal-apis?view=aspnetcore-10.0). **Adapt** typed dependency injection and existing Development-only route composition for the read-only profile. No upstream source copied.


## I-005.6 — Integration evidence

- REF-023: [Playwright Python locators](https://playwright.dev/python/docs/locators) and [browser context](https://playwright.dev/python/docs/api/class-browser): **Integrate** a pinned test-only runner using accessible roles, auto-waiting assertions and reduced motion. No runtime package or copied upstream code; browser checks are limited, not a full accessibility audit.
- REF-024: [ASP.NET Core environments (.NET 10)](https://learn.microsoft.com/en-us/aspnet/core/fundamentals/environments?view=aspnetcore-10.0): **Adapt** explicit Development and Production environment startup and route checks on the real server rather than adding an in-memory server package.
- REF-025: [GitHub setup-node lockfile guidance](https://github.com/actions/setup-node/blob/main/docs/advanced-usage.md): **Adapt** committed lockfile and `npm ci` for integration CI. Keep supported Node 24 LTS; review existing package versions and audit before release. No external runtime code imported.

## A1 — Local text AI (2026-12-16)

- REF-021: **Integrate API only** — [chat](https://docs.ollama.com/api/chat), [structured outputs](https://docs.ollama.com/capabilities/structured-outputs), [local FAQ](https://docs.ollama.com/faq), [qwen3:8b](https://ollama.com/library/qwen3:8b). Use original HTTP adapter; no upstream code, packages or model weights imported. Runtime version, digest, local-only configuration and licensing verification at real-model acceptance. Defer lifecycle orchestration.

## 2026-12-18 | REF-023 local Studio audition

Integrate browser APIs only for the AC-021/024 PC preview. [Voice locality](https://developer.mozilla.org/en-US/docs/Web/API/SpeechSynthesisVoice/localService) and [cancel](https://developer.mozilla.org/en-US/docs/Web/API/SpeechSynthesis/cancel) guide admission and cancellation. No copied upstream code, redistributed voices or new runtime dependencies. Verify browser and OS behavior locally. REF-006/019/020 remain deferred for physical media.

### H2.1b TLS/WSS evaluation checkpoint

Reviewed upstream documentation for candidate APIs, not a selected firmware dependency: [ESP-TLS ESP32-S3 guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/protocols/esp_tls.html) (private CA, mandatory peer verification); [Espressif WebSocket component source](https://github.com/espressif/esp-protocols/tree/master/components/esp_websocket_client) (candidate, version/header/SDK availability unverified); [Arduino NetworkClientSecure guide](https://github.com/espressif/arduino-esp32/tree/master/libraries/NetworkClientSecure) (CA validation candidate); [ESP-IDF partition guidance](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/partition-tables.html) (PHY calibration and Wi-Fi persistence risk); [Kestrel endpoints](https://learn.microsoft.com/aspnet/core/fundamentals/servers/kestrel/endpoints?view=aspnetcore-10.0) (explicit HTTPS listener candidate). No imported code or added deployed library; exact SDK headers, build pins, licenses, and NVS/PHY effect remain gates for selection. Optional Python packages already present in the test executor (websockets 16.0 BSD-3-Clause, cryptography 50.0.0 Apache-2.0 OR BSD-3-Clause, jsonschema 4.26.0 MIT) are tests only; no installation or redistribution in update. Do not contact vendor agent/cloud services.

H2.2 adaptation checkpoint: use built-in [.NET WebSocket support](https://learn.microsoft.com/dotnet/fundamentals/networking/websockets) and Kestrel HTTPS in the pinned net10.0 Host; no upstream code or new package imported. [ESP32-S3 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf) specifies the 2.4 GHz Wi-Fi radio; no 5 GHz firmware assumption. Native WSS/TLS library selection, exact revision/licensing, certificate time and NVS/PHY isolation remain deferred until installed SDK audit.

H2.3 checkpoint: [Espressif v6.0 PHY configuration](https://docs.espressif.com/projects/esp-idf/en/v6.0/esp32s3/api-reference/kconfig-reference.html), [RF calibration](https://docs.espressif.com/projects/esp-idf/en/release-v5.3/esp32s3/api-guides/RF_calibration.html): documented automatic NVS storage when enabled, full runtime calibration without automatic load/store when disabled. Installed SDK flags make this a blocker; do not claim RAM Wi-Fi storage alone protects factory calibration. [Links2004 arduinoWebSockets](https://github.com/Links2004/arduinoWebSockets) candidate 2.7.2, release short revision 8d0744e, LGPL-2.1. Exact pinned tag files not retrievable in this review; master implementation indicates `setInsecure()` fallback without CA and README describes per-frame size control. Deferred pending pinned source verification, complete-message bounds/fragmentation, TLS verification and license review. No imported code or dependency installed. ESP-IDF WebSocket component remains a candidate for a separately configured SDK. Device JSON parser/adapter is original protocol-specific code using existing SessionWindow and renderer, not an upstream driver.

H2.4: **Adapt APIs only**, no driver source copied. ESP-IDF [Wi-Fi API](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/network/esp_wifi.html), [ESP-NETIF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/network/esp_netif.html), [SPI flash API](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/spi_flash/index.html), [Mbed TLS 4 X.509 fields](https://arm-software.github.io/CMSIS-mbedTLS/latest/structmbedtls__x509__crt.html), [RFC 6455](https://www.rfc-editor.org/rfc/rfc6455). Use the existing exact installed SDK archive hashes recorded in the build tool; API signatures checked at compile time. No additional runtime library, new license obligation or change of M5GFX/Arduino versions. SDK provenance remains the installed Arduino 4.0.0 binary package, not a verified matching upstream commit for the IDF dirty build. New original framing/time policy and callback are not proof of actual TLS session authentication.

H2.5: **Adapt APIs only**, no copied upstream implementation: Mbed TLS 4 migration guide (https://github.com/Mbed-TLS/mbedtls/blob/development/docs/4.0-migration-guide.md), ESP-IDF v6 migration (https://docs.espressif.com/projects/esp-idf/en/stable/esp32/migration-guides/release-6.x/6.0/security.html), Mbed TLS base64 API (https://arm-software.github.io/CMSIS-mbedTLS/latest/base64_8h.html). Installed binary core remains pinned; official documented APIs, actual local compile required. No package added.

H2.6: original bounded SPSC bridge using standard C++ acquire/release atomics and existing FreeRTOS task API from the installed pinned ESP32-S3 SDK. Reuse fixed M5GFX renderer and .NET Kestrel routing; no upstream code copied, no new runtime packages. Optional existing Python cryptography test library used for explicit offline identity creation, not installed by source sync.

## 2026-12-19 | H2.10 physical Studio

REF-010/011: reuse the existing pinned Vite/React toolchain and adapt opt-in server-side loopback request boundary and cancellable UI lifecycle. REF-005/006: retain application-owned behavior, separate physical telemetry/control from local preview and reuse the exact existing wire revision. No upstream code or dependencies imported. See ADR-0019.

## 2026-12-19 | H2.11 LCD behavior and one-console launcher

REF-005/006: retain layered renderer, application-owned state and authenticated session/TTL behavior. Reuse existing original affection geometry and approved wire pair; defer other physical expressions to a separate contract and firmware review. REF-010/011: reuse Vite and React without additional tooling dependencies. No upstream source or assets imported. See ADR-0020.


## 2026-12-19 | Local PC transcription

Adapt faster-whisper 1.2.1 and the pinned Systran multilingual small model for
AC-020/024. MIT project and model; local CPU int8, VAD and bounded PCM. See
ADR-0024 for the exact revision and sample limitations. Medium was evaluated
on one synthetic Ukrainian sample and deferred due to latency without a
quality gain. No upstream source copied. Physical audio remains deferred.


## Contextual text evaluation and adoption

| Reference | Revision and license | Decision |
|---|---|---|
| REF-026 — [XLM-R base](https://huggingface.co/FacebookAI/xlm-roberta-base/tree/e73636d4f797dec63c3081bb6ed5c7b0bb3f2089) | `e73636d4f797dec63c3081bb6ed5c7b0bb3f2089`, MIT model card; asset hashes in `scripts/contextual-text/assets.json`. | Adapted as the default CPU masked-language scorer for local Ollama launches. Local safetensors only; no remote code. |
| REF-027 — [LibreOffice dictionaries](https://github.com/LibreOffice/dictionaries/tree/79195b017e6d70151337856c59e7d13d311d6630) | `79195b017e6d70151337856c59e7d13d311d6630`. UK MPL 1.1, PL lists GPL 2/LGPL 2.1/MPL 1.1/Apache 2.0/CC BY 4.0, EN SCOWL terms. Original notices and license files are downloaded with the dictionaries. | Integrated as local read-only spelling data. Preserve notices when redistributing. |
| REF-028 — [wordfreq](https://github.com/rspeer/wordfreq) | PyPI 3.1.1 wheel SHA-256 `4b1c6ecffc6198be3396d5cf871c4423ca71c907c231348d352dd54d62b97473`. Apache-2.0 code; frequency data has CC BY-SA 4.0 attribution and additional source notices. | Integrated as a local candidate prior. Preserve upstream attribution and review data terms before redistribution. |
| REF-029 — [Spylls](https://github.com/zverok/spylls) | PyPI 0.1.7 wheel SHA-256 `0c7fa4b66615f390bd12fd37939b85934c012309fd3cce8584844c54270b7776`, MIT. | Integrated for read-only Hunspell lookup in Python 3.12. |
| REF-030 — [Transformers](https://github.com/huggingface/transformers/tree/47b0e478f324b54f177ea7998a0791870fdd0324) and [PyTorch](https://github.com/pytorch/pytorch/tree/ba56102387ef21a3b04b357e5b183d48f0afefc7) | Transformers 4.57.3 Apache-2.0, PyTorch 2.8.0 CPU BSD-3-Clause. Versions pinned in requirements. | Integrated in the isolated local Python runtime. CPU avoids taking GPU memory from Ollama. |
| REF-031 — [Speliuk](https://github.com/BonySmoke/speliuk) | PyPI 0.0.2 package is MIT; exact source revision and full asset rights remain unverified. Its cited [KenLM model](https://huggingface.co/Yehor/kenlm-uk) is CC BY-NC-SA 4.0. | Deferred. No package or model imported. See [feasibility](ai/speliuk-feasibility.md); require pinned source and isolated benchmark before adoption. |

This is an experimental AC-022/023 increment supporting AI-005/006.
The owner enabled this stage by default for local Ollama launches. Held-out accuracy and latency review continues.

## H3 camera ownership comparison

| Reference | Revision and license | Decision |
|---|---|---|
| REF-033 — [Espressif camera SCCB](https://github.com/espressif/esp32-camera/blob/823cf9d4056e47a926a095d9f7a3a250a9ee99cd/driver/sccb-ng.c) | `823cf9d4056e47a926a095d9f7a3a250a9ee99cd`, Apache-2.0. Manifest requires ESP-IDF >=5.1 and esp_jpeg ^1.3.1. | Reference only. Source explicitly tracks bus ownership. Installed SDK binary has a corresponding flag and guard. Exact source-to-binary equivalence and runtime behavior remain unverified. No source or package imported. |
