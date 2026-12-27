# H3 read-only hardware review

2026-12-21 | AC-010–015 | Source and installed SDK review complete. Physical
capabilities and safe motion remain unverified under Companion firmware.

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
`1931cd57af79ea9a2670b07eb840090848df43a069848acf7dd53b76b77d8b96`
using the ESP32-S3 compiler. The earlier generic Xtensa invocation emitted a
big-endian object and did not establish ESP32-S3 compatibility. The probe now
checks the ELF class, byte order, machine and relocatable type.
Three SDK inventory tests also passed. No linked firmware image was produced.

## Partial link and initialization review

Run `python -I -B firmware/tools/Compile-KoKoH3-Probe.py --link-only`.
The ESP32-S3 relocatable link resolved the four camera API entry points from
the pinned archive. It retained 67 unresolved symbols for the rest of the SDK.
This is not a full firmware link. Temporary objects were removed on D:.

`python -I -B firmware/tools/Review-KoKoH3-Init.py` inspects direct
`R_XTENSA_ASM_EXPAND` relocations from camera init/deinit. The local archive
exposed GPIO configuration, SCCB/I2C setup and teardown, DMA allocation and
release, heap allocation and task delays. The partial link also included NVS
symbols from the archive. Direct relocation traversal did not establish an
NVS write path from these roots. Indirect callbacks, ROM functions and SDK
internals remain outside this check, so flash-write isolation is unproven.
No motor or power isolation claim follows from these results.

Five SDK and review tests passed. Next review the exact K151 pin map and shared
I2C ownership, then build a bounded initialization candidate with flash-write
guards and a full link audit.
Any physical read requires a separate reviewed build and owner approval.
Motion, calibration and power switching remain a separate H3 gate. H4 audio is
separately gated.

## K151 pin map and shared bus review

The pinned REF-003 board configuration specifies camera D0–D7 as
39, 40, 41, 42, 15, 16, 48, 47, with VSYNC 46, HREF 38 and PCLK 45.
It uses an external 20 MHz clock and the existing I2C bus on SDA 12,
SCL 11, port 1. The source leaves camera power-down, reset and clock output
unconnected. These values describe the upstream board configuration. The actual
unit has not been electrically verified.

K151Pins.hpp checks camera pins against a selected set of board pins.
InterfaceProbe.cpp constructs a compile-only RGB565 QVGA candidate with one
PSRAM frame buffer. Its numeric port check does not establish bus ownership.
The upstream board shares I2C with the display, power expander and head touch.
The installed M5GFX source warns that shared transactions need serialization.
The camera archive contains SCCB setup and teardown paths that can interact
with the bus. The follow-up below identifies an ownership guard. Coordination
with M5GFX remains unverified. Keep the candidate off the device pending review.

The ESP32-S3 compile and target assertions passed. The relocatable camera link
resolved four API symbols and retained 68 unresolved symbols. This is a partial
link only. No device, serial port, camera or motor was accessed. Next, establish
bus ownership and serialization and audit the complete linked initialization
path before proposing a separately approved physical trial.

## SCCB lifecycle audit

Run `python -I -B firmware/tools/Review-KoKoH3-Sccb.py` against the pinned SDK.
Direct Xtensa relocations show SCCB_Init calling i2c_new_master_bus,
SCCB_Use_Port conditionally calling SCCB_Deinit, and SCCB_Deinit calling
i2c_master_get_bus_handle, i2c_master_bus_rm_device and i2c_del_master_bus.
The earlier audit inferred a borrowed-bus deletion risk from these calls.
The follow-up mapped the literal relocation to sccb_owns_i2c_port and found
a conditional branch before deletion. SCCB_Use_Port clears ownership in the
corresponding binary path. The earlier inference was too strong. The structural
check now records this guard, and the pinned upstream source agrees with the
ownership design. Runtime state and indirect calls remain unverified.

The installed M5GFX 0.3.1 common.inl identifies foreign buses and leaves them
owned by the application, while requiring the application to serialize access.
The inspected file SHA-256 is
`F366FF4C563A345ED16E11B1E4665CBF4D1FDAF563B0A1E487F97DCA48C2860A`.
No common lock or camera ownership contract has been established.

Keep the camera candidate compile-only. Retain the installed SDK as the candidate
for borrowed-bus operation. REF-033 provides a source-level comparison, with no
code imported. Exact equivalence to the SDK binary is unproven. Next verify
failure and teardown with mocks and establish serialization with display and
touch, then audit full linked initialization and flash guards. No hardware trial
is approved by this review.

## Shared bus coordination candidate

SharedBusGate.hpp provides a nonblocking, scoped application lease for
synchronous participants. It leaves bus ownership with the caller. A failed
lease must defer the operation without touching the bus. The native mock test
covers competing display, touch and camera operations, early exit and scope
unwinding. MSVC executed the test locally; ESP32-S3 compiled it. CI is configured
to run the native test with UBSan.

The gate is a candidate and is not connected to M5GFX or the camera SDK.
It cannot serialize library-internal operations unless all relevant call paths
participate. No SDK cleanup or device behavior was tested by these mocks.
Next map display and touch call sites, verify camera failure/cleanup behavior,
and establish the required execution context before full linking.

## Camera session and cleanup candidate

CameraSession.hpp coordinates explicit start, bounded RGB565 copying and stop.
SdkCameraAdapter.hpp binds the installed camera API for compile review only.
Every acquired frame token is returned, including invalid or cancelled frames.
Initialization or teardown failure faults the session and prevents automatic
retry. A stop request invalidates pending captures. A busy stop must be retried
after the current operation finishes. A new explicit start is required after
successful stop. The caller must enforce one session for the SDK singleton.

Start and stop take the shared bus lease. Frame acquisition uses a separate
operation lease to avoid holding I2C while waiting for DMA. The pinned SDK's
direct frame call graph contains no SCCB or I2C calls. Indirect calls and
external SDK functions remain outside this check. Frame acquisition may block;
stop latency and SDK cleanup after failed initialization require further audit.
The caller must ignore output when capture returns cancelled.

Native fake tests cover busy access, invalid frames, insufficient buffers,
return of frame tokens, stop during capture and faulted lifecycle states.
The head-read probe now takes the shared lease. M5GFX has no integration with
this gate yet. Its display initialization and any internal touch/power access
must be mapped before claiming serialization. No physical capture occurred.

## Display integration review

The current H2 stable entry point calls display.init() in setup(),
display.getTouch() in loop(), and canvas.pushSprite() in render(). Rendering
can also be invoked by show(), including the stop path. These calls currently
belong to the Arduino loop context. Network work runs separately. The H2 image
has not been modified by this H3 review.

For a future H3 integration, keep display and touch on the same owner context.
Route camera initialization and teardown through that context, using the same
gate. Review M5GFX transfer completion and internal bus access before releasing
the display lease. Avoid holding the gate across frame waits. The stop path must
remain responsive while a capture is pending. A busy camera stop needs an owner
retry and must prevent new captures. No camera task or display integration is
enabled in the current candidate.

## Display access and link review candidate

DisplayAccess.hpp wraps display initialization, touch reads and presentation
with the same gate used by camera initialization and head reads. The M5GFX
adapter waits for destination DMA after presentation. Callers must inspect the
busy result and defer the operation. Native mock tests passed for contention
and failure. Hardware ownership and M5GFX behavior remain unverified.

Build-KoKoH3-LinkReview.py stages an inert sketch and requests a complete link.
The installed Windows Arduino recipes failed on paths containing spaces. A
temporary junction also failed during platform discovery and was removed.
Arduino CLI attempted installation of its bundled discovery tools during that
attempt.

## Full link and image audit (2026-12-22)

The script now maps the common D: parent to a temporary space-free drive and
blocks package downloads. The inert link passed and repeated with the same hash:
418,672 of 5,177,344 bytes, ELF SHA256
`f7b8053b2cac88bfe77c14ad133bd677f7bfd6a0026fb71158e7ca3e20d75f88`. `setup()` and
`loop()` are empty, no code outside the probes references them, and every guarded
flash and NVS writer resolves to its deny wrapper. A test sketch that called a probe
from setup, a pointer and a constructor was rejected.

This is static evidence. Indirect calls, ROM and direct register writes are not
modelled. The hash may change with another drive letter. No app image was retained
or uploaded, and no device was accessed.
