# H1 physical evidence

## H1.2 RC | 2026-12-18

* ESP32-S3, 16 MiB flash. Arduino ESP32 4.0.0, bundled ESP-IDF v6.1.1-dirty, M5GFX 0.3.1, esptool 5.7.0. M5Unified 0.3.1 installed but no broad M5Unified startup. FQBN and linker guard flags in firmware/tools/Build-KoKoH1-Review.ps1. The repository build script is compile-only and keeps output outside the project.
* Application 481184 bytes at OTA1 0x510000. SHA-256 1d8979d75101be92b2bc02fd0e8705a1a6d18e8bfae6a1fb75bb30200aaef0c1. ELF SHA-256 80a6958d50f3e0dba263d35b6b1775fa4babbc9944948938cb39262015225297.
* Installer compared the entire flash before the first boot. Only the expected application and second OTA metadata sector differed. OTA0 at 0x20000 preserved. Trial PENDING, touch and explicit confirmation, then VALID/PASS at 30162 ms. After a separate RTS reset, VALID/WAIT at 5015 ms and VALID/PASS at 15092 ms after LCD input. Both PASS lines reported heap_free 344656 and psram_free 8230096. Owner observed blinking and working LCD touch. A monitor footer about no reboot refers to the monitor itself.
* One warm restart demonstrated. No cold boot series, post-confirmation full readback, restore proof, long-term performance claim or motor isolation certification. The accepted trial must not be reinstalled. The installed sketch is preserved in firmware/KoKoH1. No installer is included.
* 320x240 RGB565 canvas. Dot pitch 6, radius 2.25, seeded blink/gaze, breathing, 360 ms pose interpolation. StudioGeometry.hpp lists 12 poses. H1 selects neutral and happy. Current React parity needs the latest Studio source. No head zones, networking, protocol implementation, audio, server calls or servo commands. Serial is diagnostic only. Local taps are debounced and rate limited. The trial confirmation gesture is inactive on VALID boots.

## Historical record | 2026-12-16

Status: first boot demonstrated; H0/H1 acceptance OPEN. No further write or activation approved by this document.

## Identity and chronological evidence

Owner's ESP32-S3 K151, 16 MiB flash, USB-Serial/JTAG COM3; Secure Boot/encryption disabled in initial read-only inspection. Factory 1.6.2 in OTA0 (0x20000); Companion Guard in OTA1 (0x510000), capacity 5177344 B. Factory table retained. Guard toolchain Arduino CLI 1.3.1, ESP32 core 4.0.0, ESP-IDF v6.1.1-dirty, M5GFX 0.3.1, QSPI `PSRAM=enabled`, DIO 80 MHz; M5Unified 0.3.1 installed but not used for startup. Build script `firmware/tools/Build-KoKoH1-Review.ps1`. Owner Windows compilation: 478347 program bytes, 25548 static RAM, actual app 478496 bytes. App SHA-256 from the original stage script: `a34fa8f1b77ea2cec00cbea55e0dc84c02a52900c1ff43578a8e690cbc799399`; internal validation hash `592fa1db9d298ef5dbd18452d90f811261db3ebea8f887efa782386e13fc73f9` is a different field. Latest Guard artifact ZIP and disassembly ZIP not available for a new independent binary review.

| Event | Evidence / result |
|---|---|
| Stage | Owner terminal: `STAGE PASS: application bytes match; all bytes outside the written image unchanged.` OTA0 selected; reviewed app written at 0x510000. |
| Select | Historical transcript reports `SELECT PASS` for second OTA metadata sector; original script now supplied. |
| Boot | Owner saw Dot Matrix, blinking and some LCD response; no observed movement or RGB illumination. Not electrical isolation proof. |
| Telemetry | Serial excerpt `uptime_ms=226548 heap_free=345300 psram_free=8230096`. Short observation only. |
| Reset | `rst:0x15 (USB_UART_CHIP_RESET)` followed by factory app from 0x20000, version 1.6.2. |
| Metadata | Owner read 8192 B at 0xD000: record 1 seq=1 state=2 (VALID), record 2 seq=2 state=4 (ABORTED). Consistent with intentional deferred OTA confirmation and rollback. |
| Current | Last known factory selection; owner reports H1 image remains. Actual new full post-boot audit not supplied. |

Source: owner terminal logs reproduced in supplied previous-chat transcript and owner observations; distinguish prior agent-reported ELF/disassembly results from independently executed checks. First staging preserved bytes outside the image, not proof of preservation after runtime. Full restore untested. Do not upload raw snapshots (may contain credentials). Keep backups outside the repository. Never use standard Arduino Upload or merged image with mismatched offsets.

## Open gates and decisions

- Review complete post-boot snapshot against exact staged image (NVS/calibration, bootloader, table, factory app, Companion app, assets and reserved regions; distinguish OTA and coredump changes). Factory also booted, so differences alone do not attribute cause.
- Guard wrappers are not hardware protection; raw flash/core dump paths remain. Fixed board initialization does not prove motor rail isolation; confirm reset/power behavior.
- Current H1 implements only LCD touch and Neutral/Happy. No head driver, Affection hearts or Wi-Fi. Preserve React visual source; separate head zones from LCD. No second behavior engine.
- Design narrow, explicit OTA acceptance only after reviewed health checks and owner authorization. Current blanket partition guards and deferred confirmation are intentional. Do not blindly mark valid, re-run initial Stage or Select scripts, or bypass rollback. Old Stage requires erased OTA1; old Select requires original erased second metadata sector.
- Ten cold boots, stable offline UI, repeatable touch, protected-data audit, safe motor state and recovery remain open. H2 transport waits for canonical contract freeze and H1 review. Keep :5080 and :11434 loopback-only; no vendor cloud dependency.

## Offline audit

See firmware/README.md for exact command. `Audit-KoKoH1-Offline.py` verifies original baseline and app hashes, stage byte comparison and saved OTA metadata CRC/state. Optional existing full post-boot snapshot adds regional comparison. No device I/O; no files are written. Synthetic test success is not a real audit.

### Owner-side offline audit result (2026-12-16)

The owner ran the auditor using Python 3.12: 9/9 synthetic tests passed (0.190 s). Actual saved stage snapshots and reviewed app hashes passed the image-only comparison. Saved OTA0 seq=1 VALID and OTA1 seq=2 ABORTED records both passed CRC validation. This confirms historical staging integrity and the recorded rollback state; it is not a new device read. Full post-boot Flash audit was explicitly not performed (no full snapshot supplied). H0/H1 remain open. No write or OTA acceptance is approved.

### Follow-up owner observation | 2026-12-18

The passive monitor reported five VALID/PASS telemetry samples and four admitted short physical LCD taps, minimum free heap 344656 bytes. No screen touch from Studio should be expected without H2. This was a short no-reboot observation; keep cold-boot, isolation, recovery and soak gates open. No new flash access in H2.1a.
