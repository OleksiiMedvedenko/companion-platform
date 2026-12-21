# H3 read-only hardware review

2026-12-21 | AC-010–015 | Source and installed SDK review complete. Physical
capabilities and safe motion remain unverified under KoKo firmware.

## Findings

| Area | Evidence | Next verification |
|---|---|---|
| Head touch | M5Stack `hal_head_touch.cpp` uses Si12T and recognizes press, release and directional swipes. The BSP exposes three intensity channels. LCD touch is already a separate H2 input. | Read-only sampling of the three zones, noise and release timing. Check mapping on the actual unit before publishing events. |
| Motion | M5Stack `hal_servo.cpp` uses a serial servo bus, reads position and may write calibration to settings. BSP `begin()` initializes the expander and enables servo power. | Review boot/reset power state, calibration provenance, current limits, mechanical support, feedback and fail-safe behavior. A separately approved one-axis test follows. |
| Camera | The pinned local ESP32-S3 SDK contains `esp_camera.h` and a camera archive. M5Stack's capture wrapper can also play a shutter sound. | Verify K151 camera pin map and clock, memory use and frame release in a bounded build. Require explicit capture consent and keep audio disabled. Link and physical capture remain untested. |

The manufacturer describes a two-axis base and three-zone touch panel. Published
travel ranges and example angles are not safe limits for our unit. Do not copy
them into the motion policy. The installed H2.13 application and recovery images
remain unchanged. No bus, serial port, camera or motor was opened during this review.

## Reproducible SDK inventory

Run `python -I -B firmware/tools/Inspect-KoKoH3-Sdk.py --arduino <ArduinoCLI>`
against the existing D: installation. It verifies the DIO/QSPI configuration,
camera header and archive hashes and checks the declared camera API names.
It prints JSON and exits nonzero for missing or changed files. The check proves
file identity and declaration presence only. It does not prove linking, pin
correctness, camera operation or motor isolation. Three mocked unit tests cover
missing files, changed hashes and missing API declarations.

## Decisions

Use the existing pinned Arduino 4.0.0 / M5GFX 0.3.1 / M5Unified 0.3.1 baseline
for a bounded compile-only spike. Adapt documented interfaces only. Keep the
vendor BSP initializer out of the read-only path because it enables servo power.
Keep camera capture off by default, release every acquired frame and bound
buffer sizes and timeouts. Review SDK initialization and flash write paths before
any target build is proposed for deployment.

## Compile-only interface probe

`firmware/h3-review/InterfaceProbe.cpp` compiled to an Xtensa ESP32-S3 object
with the installed 15.2.0 toolchain and pinned SDK. It checks camera function
signatures, validates bounded RGB565 frame metadata, and compiles an I2C
output-register read against the SDK. It has no runtime entry point or bus,
camera or motor initialization. The Si12T register and bit layout were derived
from the pinned REF-003 driver. The portable decoder covers all 256 raw values
and frame boundary assertions compiled for the target. Native execution is
included in firmware CI and awaits remote confirmation.

Run `python -I -B firmware/tools/Compile-KoKoH3-Probe.py` on the existing
Windows D: installation. Objects are created in a temporary D: directory and
removed after compilation. The successful interface object SHA-256 was
`2bcd6b6d1b509393e6ec4770526414d2f29a3ec10d3ca814780385d438141299`.
Three SDK inventory tests also passed. No linked firmware image was produced.

Next is an initialization side-effect review and a bounded link-only probe.
Any physical read requires a separate reviewed build and owner approval.
Motion, calibration and power switching remain a separate H3 gate. H4 audio is
separately gated.
