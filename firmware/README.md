# KoKo firmware | H2.9 Stable installed

## Current state (2026-12-19)

H2.9 Stable is the installed permanent OTA1 VALID image; complete physical trial, exact protected storage comparison, acceptance and reboot telemetry are documented in [H2 physical evidence](../docs/H2-PHYSICAL-EVIDENCE.md). H1.2 RC remains the saved recovery baseline, not the current firmware. Files below are retained in their reviewed paths to avoid invalidating toolchain/build evidence, not reorganized by renaming immediately after physical verification.

- `KoKoH1/`: offline stable diagnostic renderer and LCD.
- `device/`: portable device/v1 codec, policy, session, TTL and render pipeline.
- `radio-review/`: pinned SDK radio/TLS adapter and flash deny wrappers.
- `h2-trial/`: temporary pending-OTA-only diagnostic build.
- `h2-stable/`: Accepted H29 PENDING/VALID implementation; all application flash writes denied. See [stable runbook](../docs/H2-STABLE.md).
- `h2-expressions/`: explicit H212 stage profile for guarded 12-pose audition (candidate only); see [expression runbook](../docs/history/H2-EXPRESSIONS.md).
- `tests/`: native/mocked regression sources; `tools/`: compile/review and explicitly gated historical recovery tools.

Do not invoke historical H27/H28 install/retry scripts again. New physical activation needs a new reviewed artifact and approval. The following H1-specific description is retained for the historical recovery baseline, not normal H29 operations.


The sketch under KoKoH1 matches the reviewed RC source. See [hardware evidence](../docs/H1-PHYSICAL-EVIDENCE.md). No upload is needed. Keep binary output, snapshots, credentials and installation scripts outside this tree.

## Build configuration (confirmed RC)

Preserve Arduino CLI 1.3.1, Arduino core 4.0.0, M5GFX 0.3.1 and installed M5Unified 0.3.1. The preceding Studio app compiled on the owner's Windows environment: 583328 bytes, IDF 6.1.1-dirty, valid checksum and digest. The Guard candidate compiled on the owner’s Windows PC: 478496-byte image, valid checksum and digest. Run `firmware/tools/Build-KoKoH1-Review.ps1` with the existing K: mapping. No global SDK changes or USB access. It changes PSRAM option from OPI to QSPI (`PSRAM=enabled`) based on the official K151 Quad PSRAM specification; first physical boot reported 8230096 bytes free PSRAM; cold-boot stability remains unverified. The app slot is 5177344 bytes regardless of CLI's reported 16 MiB maximum. Review archive excludes bootloader, boot_app0 and merged image.

The candidate uses direct M5GFX fixed StackChan initialization instead of full M5Unified startup, preserving the existing renderer and offline diagnostic state. M5GFX 0.3.1 fixed-board configuration skips cached detection writes. Linker wrappers deny NVS initialization and ordinary writes except for the scoped OTA trial confirmation; the program refuses LCD startup if its NVS guard was not reached. Wrapper presence is not proof of call coverage. Same-object calls, raw flash paths, startup before the wrappers, and bootloader writes require separate review. No servo power isolation claim is made. The official StackChan body has a separate motor power controller; verify reset defaults and rail isolation before any deployment. Do not use the generated merged image or ordinary Arduino Upload: observed app offset 0x10000 and boot_app0 offset 0xE000 conflict with the factory table.

References: https://github.com/espressif/arduino-esp32/blob/4.0.0/cores/esp32/esp32-hal-misc.c ; https://github.com/m5stack/M5GFX/blob/0.3.1/src/M5GFX.h ; https://github.com/m5stack/M5GFX/blob/0.3.1/src/M5GFX.cpp ; https://docs.m5stack.com/en/StackChan/ . License and immutable revision audit remains open.

## Studio design port

Source: owner's supplied `companion-platform(1).zip`, `src/Companion.Web/src/features/face/faceModel.ts`, `faceAnimation.ts`, `faceRenderer.ts`. No changes to those files. `tools/generate-face-geometry.mjs` directly evaluates the TS pose definitions and emits all twelve C++ poses plus dot-coordinate parity fixtures. The source SHA256 is embedded in the generated header. Regenerate from repository root with Node 22 (`node --experimental-strip-types firmware/tools/generate-face-geometry.mjs`). `StudioGeometry.hpp` ports cubic contour sampling (8 samples per segment), point-in-polygon and the fixed 6-pixel grid. `StudioAnimation.hpp` ports smoothstep/360 ms blending, blink and double-blink, gaze envelopes, breathing, expression bounce and happy blush. PRNG differs from JS Math.random; renderer uses 16-bit RGB and integer circle centers/radii rather than Canvas antialiasing and per-pixel gradient. Full visual equivalence is unverified. Only neutral/happy are selected by the H1 diagnostic touch state; remaining pose data is not exposed as commands. Soft skin, speech articulation, tears and other expression effects are deferred. No separate authoritative behavior engine. The H1 offline touch state is a diagnostic only; it is not the future H2 command admission policy.

M5Canvas uses a 320x240 RGB565 sprite (153600 pixel bytes plus overhead); allocation failure prevents the diagnostic loop. The 40 ms render interval is a scheduling choice, not a measured frame rate. API reference: https://docs.m5stack.com/en/arduino/m5gfx/m5gfx_canvas and https://github.com/m5stack/M5GFX/blob/0.3.1/src/M5GFX.h . No new dependency. LCD touch only; no head touch zones, servo commands, RGB, camera, mic, speaker, network, remote update or AI implementation.


## Trial policy

Only an eligible pending OTA1 trial after diagnostics and a deliberate hold can request one SDK confirmation. The exception permits one 4 KiB erase at absolute 0xE000 followed by one 32-byte VALID record. A VALID boot never needs reconfirmation. The firmware remains write-capable. Never use ordinary Arduino upload or a merged image. Replacing OTA1 would replace the working app. OTA0 is reserved for the factory image. New deployment requires a new review and explicit authorization.

## Native tests

Run all native tests with `py -3.12 -B scripts/run-native-tests.py`. It uses g++, or
installed Visual Studio C++ tools with AddressSanitizer. Manual alternative:
From firmware/tests compile each cpp using `g++ -Imocks -std=c++17 -Wall -Wextra -Wpedantic -Werror -fsanitize=undefined` with a separate executable output outside the repository. Run each executable and run confirm_test separately for arguments 0 through 20. The mock models SDK calls and cannot establish hardware safety. Audit-KoKoH1-Offline.py checks the original Guard stage only. The RC build helper records ELF evidence and checks partition identity without access to any owner's backups.
