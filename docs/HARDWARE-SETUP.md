# Hardware readiness and verification checklist

Current state on 2026-12-18 is H1.2 RC in OTA1, confirmed through one warm reset. Use [physical evidence](H1-PHYSICAL-EVIDENCE.md). The following notes are historical.

**Checkpoint note (2026-12-16):** Historical pre-arrival planning document. Hardware has arrived; H1 is installed in OTA1, with recorded rollback to factory OTA0. This document does not authorize hardware access, flashing, motion, unbinding or calibration. For actual state, build and safety gates use [H1 evidence](H1-PHYSICAL-EVIDENCE.md), [Windows runbook](WINDOWS-RUNBOOK.md), [firmware README](../firmware/README.md) and [H2 design](H2-DEVICE-DESIGN.md). Any older proposed transport, angle or pin assumptions require review; do not execute historical instructions.


Status: Documentation review only; device not received, no firmware built or flashed. Target K151 (not K151-R), EAN 6972934176455. Do not use any of these notes as permission to alter the device.

## Verified upstream references (reviewed 2026-12-13)

- [Official StackChan product and factory firmware guide](https://docs.m5stack.com/en/StackChan/): first-time setup through StackChan World, 2.4 GHz Wi-Fi without captive portal, on-device settings, M5Burner recovery, account unbinding and motor warnings.
- [Official firmware](https://github.com/m5stack/StackChan/tree/main/firmware): the opened README currently lists ESP-IDF v6.1 and `fetch_repos.py` before `idf.py build`, plus host-side CMake motion tests. Search indexing showed a different SDK version; treat the README as a moving branch and verify a pinned commit before selecting a toolchain.
- [StackChan-BSP](https://github.com/m5stack/StackChan-BSP): Arduino-oriented board support package. It is not automatically a drop-in ESP-IDF component. Compare it with the firmware code and actual headers.
- [StackChan Local](https://github.com/xuruiray/stackchan-local) and [upstream issue #70](https://github.com/m5stack/StackChan/issues/70): references from the source roadmap for the later feasibility spike; compatibility, license and resource risk remain unverified in this increment.

## Before arrival (now)

- [x] Identify target device and official documentation.
- [x] Keep software behavior independent of hardware.
- [x] Record developer-reported PC baseline (RTX 4070 12 GB, 32 GB RAM, 14th-generation Intel Core i7, Windows); see [AI-ARCHITECTURE.md](AI-ARCHITECTURE.md).
- [ ] Verify exact CPU SKU, OS build, installed driver, available memory, audio devices and network capability before voice/hardware work.
- [ ] Review upstream license, exact revision and build instructions when the board is identified.
- [ ] Prepare data-capable USB-C cable and a private 2.4 GHz test network; avoid guest Wi-Fi client isolation if LAN pairing is required. No credentials in Git.

## AC-010: First boot and inventory (after delivery)

1. Record model/SKU, hardware revision, factory firmware version and serial/USB identifiers locally (redact identifiers from Git). Photograph board labels only if needed; avoid personal details.
2. Power the unmodified device, follow the current factory guide, install StackChan World from an official source if using factory pairing. Grant only necessary permissions; configure 2.4 GHz Wi-Fi. Factory services are optional for our eventual local-first architecture; avoid private conversations during the factory test.
3. Check display, touch zones, RGB, IMU, mic/speaker, camera, Wi-Fi and both servo axes. Record pass/fail, actual range and observed issues. Do not force a powered motor; follow the vendor calibration procedure.
4. Identify M5Burner and the official StackChan factory image. Confirm exact board, USB port, recovery procedure and supported backup method. Backup files may contain secrets; store outside Git. Do not unbind or flash yet.
5. If switching XiaoZhi-based firmware, the vendor requires unpairing the current ecosystem first; unbinding clears factory agent settings and conversation history. Obtain explicit owner approval after explaining consequences.

## AC-011–015: Firmware evaluation (not authorized yet)

Pin upstream commit, dependencies, licenses and matching SDK. Reproduce build before touching hardware; run upstream host tests if supported. Compare Arduino BSP, official ESP-IDF firmware and local approaches. Use actual exported headers; do not invent hardware function names. Only with approval and recovery readiness, flash a minimal adapter. Verify authenticated pairing, capability handshake, touch→face, RGB, movement limits, stop/disconnect, audio and optional camera. The baseline notes recommended vertical 5–85 degrees; verify against the exact hardware and calibrate conservatively. Measure internal heap, largest free block, PSRAM, stack watermarks, dropped frames, power and watchdog under combined load. Keep physical commands disabled until safety tests pass.

Gate H requires measured physical evidence, recovery and safe disconnect behavior. A simulated response is not proof of hardware function. Record test evidence and known limitations in a separate hardware report.

## Planned connection path (v0.2)

The Studio and current .NET host communicate through loopback HTTP. This is not a hardware transport. After arrival and inventory, verify the factory device and recovery path, then evaluate pinned upstream firmware and a thin device adapter. The intended LAN architecture is device-originated authenticated WebSocket connection to a dedicated gateway with version/capability negotiation, heartbeat, sequence and ACK; audio/video use separate bounded streams. Add pairing, TLS or an appropriately secured private LAN transport after a threat review; never expose current Development endpoints to the LAN.

First physical test: one touch event from the robot -> existing Application event pipeline -> one bounded face reaction command -> device ACK. Then validate reconnect/expiry/stop without motion, followed by controlled servo and audio gates. Factory firmware compatibility with our protocol is not assumed. USB-C is for initial identification/recovery/flashing only when verified and approved; it is not the selected runtime transport. No exact firmware pin or hardware API has been selected yet.
