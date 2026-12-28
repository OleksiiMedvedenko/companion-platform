# H3/H4 safety baseline

Date: 2026-12-22. Scope: owner K151 StackChan, before any H3/H4 image runs on it.
Prepared from source and saved files only. No USB, serial, robot access or flash.
This document authorizes nothing: each flash artifact and each physical trial needs its own approval.

Evidence labels:

- **S**: source-verified, not unit-verified. Read in the pinned or installed source.
- **D**: stated in M5Stack product documentation, not found in the pinned code. Not unit-verified.
- **I**: inference. Must be checked before anyone relies on it.
- **F**: verified from a saved file on this PC.

Sources:

- FW: [M5Stack StackChan firmware](https://github.com/m5stack/StackChan/tree/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main) at `1f49cfe` (REF-003)
- BSP: [StackChan-BSP](https://github.com/m5stack/StackChan-BSP/tree/e2f3b02dbe7f28e26a02adc72bef3aa2c545e4a0/src) at `e2f3b02` (REF-004)
- GFX: installed M5GFX 0.3.1, `src/board_detect/m5/`
- UNI: installed M5Unified 0.3.1, `src/`
- DOC: [StackChan](https://docs.m5stack.com/en/StackChan) and [CoreS3](https://docs.m5stack.com/en/core/CoreS3) pages. These are not versioned.

## 1. Wiring

Every row is **not unit-verified**. The internal I2C bus is port 1, SDA 12, SCL 11, shared by all I2C rows.

| Part | Bus and address | Pins | Reset / enable | Evidence |
| --- | --- | --- | --- | --- |
| LCD (ILI9342 C or E) | SPI | MOSI 37, SCK 36, CS 3, DC 35 | AW9523 P1_1; backlight AXP2101 DLDO1 | S: [FW stackchan.cc:568-587](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/board/stackchan.cc#L568-L587), GFX `generated/esp32s3_board_data.hpp`; reset pin name D |
| LCD touch FT6336 | I2C 0x38 | INT via AW9523 P1_2 to GPIO21 | none found | S: [FW stackchan.cc:542](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/board/stackchan.cc#L542), UNI `M5Unified.inl:2841` |
| Head touch Si12T | I2C 0x68, 100 kHz | none found | software reset/sleep register 0x09 | S: [FW Si12T.h:16-34](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/drivers/Si12T/Si12T.h#L16-L34) |
| Camera GC0308 | DVP, SCCB on shared I2C 0x21 | D0-D7 39,40,41,42,15,16,48,47; VSYNC 46; HREF 38; PCLK 45 | no GPIO reset, power-down or XCLK; external 20 MHz; reset AW9523 P1_0 | Pins S: [FW config.h:45-60](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/board/config.h#L45-L60); address and reset D |
| Servo bus (SCS0009, D) | UART1, 1 Mbaud | TX 6, RX 7 | rail switch, next row | S: [FW hal_servo.cpp:335](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/hal_servo.cpp#L335) |
| Servo rail switch | PY32 expander, I2C 0x6F, 100 kHz | PY32 pin 0, "VM EN" | high = on in vendor code | S: [FW hal_io_expander.cpp:42-44](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/hal_io_expander.cpp#L42-L44); alternate address 0x71 D |
| RGB, 12 LEDs | PY32 0x6F | PY32 pin 13 | LED registers in the PY32 | S: same file, line 48 |
| Speaker amp AW88298 | I2C 0x36, I2S | BCLK 34, WS 33, DOUT 13, MCLK 0 | AW9523 P0_2 | Pins S: [FW config.h:12-21](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/board/config.h#L12-L21); reset S: stackchan.cc `ResetAw88298`; address D |
| Mic codec ES7210 | I2C 0x40, I2S | DIN 14, shared clocks | none found | Pins S: same; address D |
| IMU BMI270 | I2C 0x69 | none found | none found | S: [FW hal_imu.cpp:48](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/hal_imu.cpp#L48) |
| INA226 battery monitor | I2C 0x41 | shunt 0.01 ohm, 8.19 A scale in vendor config | none | S: [BSP M5StackChan.cpp:320-323](https://github.com/m5stack/StackChan-BSP/blob/e2f3b02dbe7f28e26a02adc72bef3aa2c545e4a0/src/M5StackChan.cpp#L320-L323) |
| PMIC AXP2101 | I2C 0x34 | | LDO control 0x90 | S: [FW stackchan.cc:518](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/board/stackchan.cc#L518) |
| IO expander AW9523 | I2C 0x58 | outputs 0x02 (P0), 0x03 (P1) | BUS_OUT_EN P0_1, USB_OTG_EN P0_5, BOOST_EN P1_7 | S: same file, line 524; UNI `utility/Power_Class.inl:833,1361-1362` |

The camera pins do not overlap the other pins listed in `firmware/h3-review/K151Pins.hpp`, which checks this at compile time.

### Vendor servo values

These are vendor values, **not Companion limits**. Angles are in 0.1 degree. One raw step is 0.3125 degree.

| Axis | ID | Default zero | Raw range | FW angles | BSP angles |
| --- | --- | --- | --- | --- | --- |
| Yaw | 1 | 460 | 0..1000 | -1280..1280 | -1280..1280 |
| Pitch | 2 | 620 | 0..1000 | 30..870 | 0..900 |

- The two vendor sources disagree on pitch. Only FW enables stall protection, and only on pitch.
- Per-unit zero lives in vendor NVS (`servo/zero_pos_1`, `zero_pos_2`). If it is missing or invalid, vendor code writes the default there.
- Yaw "PWM mode" writes zeros to the servo's own angle-limit registers (`SCSCL::PWMMode`). Companion should not use it: it removes the limits stored in the servo.

## 2. What powers or starts something

### Vendor firmware and BSP (S)

| Step | FW `Hal::init` ([hal.cpp:23-43](https://github.com/m5stack/StackChan/blob/1f49cfe8a7e77130f996eaeeeef251fe644f9d7e/firmware/main/hal/hal.cpp#L23-L43)) | BSP `begin()` |
| --- | --- | --- |
| 1 | NVS init; may erase NVS on certain errors | `M5.begin()` |
| 2 | Board: AXP2101, AW9523, LCD, camera | head touch setup |
| 3 | head touch setup | PY32: **servo rail on**, RGB |
| 4 | PY32: **servo rail on**, RGB | servo UART and setup |
| 5 | RTC, IMU, servo UART and setup, LVGL | INA226 |

- Both set PY32 pin 0 to output, enable its pull-up and drive it high with no user action.
- Servo setup reads position, then writes torque off. It starts a motion task only through `Motion`. No position command was found in the init path, but the rail is live before torque is turned off. Whether the servos hold or twitch in that gap is unknown.
- FW board setup also writes AW9523 0x02=0x07 and 0x03=0x8F unconditionally. This turns on BUS_OUT and BOOST even on battery.
- Calling vendor `Hal::init` or BSP `begin()` is therefore not acceptable in any H3 image.

### M5Unified `M5.begin()` (S)

It sets BOOST_EN, enables the AXP2101 LDOs including the backlight, and sets charger voltage and TS mode. By default (`output_power = true`) it also requests BUS_OUT. No PY32 write was found in these paths, but the whole library was not audited. Companion H3 should not call it.

### M5GFX fixed StackChan path (S)

This is `fixed_prepare` in GFX `esp32s3_cores3.inl:214`, with register lists in `pmic_ops.hpp:37-62`. It runs in this order:

1. Measure pull levels on the SPI pins to guess whether 5 V VBUS is present.
2. AXP2101 0x23: clear bits 0-4 (DCDC under-voltage power-off).
3. AW9523 0x02: set P0_0 and P0_2. **P0_2 is the amp reset line.**
4. AW9523 0x03: set P1_0 and P1_1. **P1_0 is the camera reset line**, P1_1 the LCD reset. With 5 V VBUS, also P1_7, **the boost enable**.
5. AW9523 direction and mode: 0x04=0x18, 0x05=0x0C, 0x11=0x10, 0x12=0x13=0xFF.
6. AXP2101 0x90=0x3F (LDOs except backlight), 0x94=0x95=28 (3.3 V; ALDO3 is the camera supply per UNI).
7. With 5 V VBUS only: precharge pulses, then BUS_OUT_EN (P0_1) stays on.
8. Panel detection and setup. The backlight LDO comes on with brightness.

It does not access the PY32, so it does not switch the servo rail. A failure does not roll back the AW9523 and AXP2101 writes.

What this means:

- After display init the camera and amp are powered and their reset lines are driven high. "Disabled" in H3 means *not configured and not read*, never *unpowered*. That high releases reset is **I**, consistent with vendor reset pulses for the amp.
- On USB, 5 V BUS_OUT is enabled. Whether that feeds the base, the servo rail input or the PY32 is **unknown**.
- Battery and USB starts take different power paths, so both need testing.
- M5GFX only sets bits in 0x02 and 0x03. After vendor firmware or a USB start, a warm restart on battery may keep BUS_OUT and BOOST on (**I**; whether anything resets the AW9523 is unknown). A "battery only" check is valid only after confirmed full power loss.

### H2.13 today

[StableMain.cpp:102-104](../firmware/h2-stable/StableMain.cpp) uses this same fixed board and `display.init()`. The camera/amp reset and BUS_OUT effects above are thus already present on the unit and are not new in H3. H2.13 does not use M5Unified, the PY32 or the servo UART. It does not switch the servo rail **on or off**, and it cannot report its state.

### `esp_camera_init`

It configures the DVP pins and writes sensor registers over the shared bus. Frame capture into PSRAM is expected to start at init, not at the first frame read (**I**, from upstream driver behavior). Treat init as the start of media capture: it needs the media approval and a visible indicator. `esp_camera_deinit` is not proof that the sensor is off, because there is no power-down pin.

## 3. Servo rail state at boot

**Unknown.** The PY32 is a separate controller, and an ESP32 reset does not send it anything.

| Situation | Expected state | Label |
| --- | --- | --- |
| True power loss, then Companion boots | PY32 defaults; pin 0 default not documented in the sources read | unknown |
| Vendor firmware ran, then warm reset or reflash into Companion | Rail may still be **on** | I |
| Power button off, then on | Depends on whether the base battery keeps the PY32 alive | unknown |
| New OTA1 trial fails and rolls back | **OTA0 factory 1.6.2 boots and turns the rail on** | I, see section 8 |

### First check: reads only

Needs a separately approved image. H2.13 cannot do it.

1. Clear space around the head and keep hands off it. The owner can cut power.
2. Before display init, wait for the PY32 with a bounded timeout. The vendor allows about 1.2 s.
3. Read version 0x02, then direction 0x03/04, output 0x05/06, input 0x07/08, pull-up 0x09/0A, pull-down 0x0B/0C. A read sends only the register number. Write no value.
4. Also read AW9523 0x02-0x05 before display init. Record the previous firmware, reset type and power source. Log the raw bytes. PY32 pin 0 is bit 0 of the low byte in each pair.
5. Repeat after display init to see whether BUS_OUT changes anything.
6. Repeat for each case: full power loss, warm reset, power button, USB only, battery only. Do not boot the vendor firmware just to create a case without separate approval.

Do not send servo UART traffic to find out whether the rail is live.

**Stop** if any of these is true:

- pin 0 is an output and high, or its input level reads high;
- there is no PY32 reply, an invalid version (0x00 or 0xFF), or inconsistent reads;
- the head moves, resists by motor force, buzzes or warms up.

On stop: remove power physically and report. Do not switch the rail off from software in the same run. Turning it off is a write and needs its own reviewed step. A register that reads "off" does not prove 0 V; only a measurement does.

## 4. Head sensor

The vendor writes this before the first read (S, BSP `Si12T.cpp`; FW setup equivalent):

1. Channel enable: 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F = 0x00.
2. 0x09 = 0x0F, then 0x07 (software reset and sleep bits).
3. 0x08 = 0x22 (auto mode and response timing).
4. Sensitivity 0x02-0x06 = 0x33 (low type, level 3).

It then waits 200 ms and reads 0x10 every 50 ms.

Our `read_head_sample` only selects 0x10 and reads one byte. If the sensor has not been set up since power-up, zeros or fixed values are likely (**I**). A zero result then does **not** mean "no touch" or "sensor missing", and readings after a vendor run may differ from readings after power loss.

Stage 3 therefore needs either a reviewed setup step with exactly these writes, or a first pass labeled "presence only". These writes touch no power line, but "read-only probe" would no longer be a correct name.

## 5. Risks

| Risk | Mitigation | Checked in |
| --- | --- | --- |
| Rail already on when Companion boots | Section 3 reads, stop rule | Before stage 3 features |
| Library init turns the rail on | No vendor HAL, BSP or M5Unified begin; check symbols in the linked image | Stage 2 |
| Failed trial rolls back to factory, which powers the servos | Clear area and power cut-off at every trial; decide on a fallback image | Before the first stage 2 flash |
| Crash writes a core dump and blocks the existing restore tool | Resolve section 8 gap 3 | Before the first stage 2 flash |
| Supply dip from BUS_OUT, LEDs, audio or servos resets the board | One load at a time; log reset reason and voltage | Stages 3-6 |
| Shared I2C collision between touch, camera, PY32, PMIC | One bus owner, bounded waits, fault counters | Stages 2-3 |
| Camera captures without the owner knowing | Init only after approval; indicator; no storage or upload by default | Stage 3 |
| Motion hits an end stop or a cable | Agreed limits, low speed, one axis, stall response | Stage 4 |
| Wrong zero position | Read position before torque; never write vendor NVS | Stage 4 |
| Lost host connection or stuck task during motion | Local watchdog and rail-off, independent of Wi-Fi | Stage 4 |
| Loud or sustained amp output | Muted at boot, agreed volume cap | Stage 5 |
| Heat or battery stress | Measured, time-limited runs, owner present | Stages 4-6 |

## 6. Emergency stop and power isolation

Known:

- The base has a USB-C port and a 550 mAh battery; the CoreS3 has its own USB-C port. Vendor text says to press and hold the left button to power off and to click RST to reboot (D).
- **Unplugging USB is not an emergency stop**, because the battery can keep the robot running.
- **RST is not an emergency stop**: the PY32 may keep the rail on (I).
- The software Stop in H2.13 covers display output only. It knows nothing about servos.
- M5Stack warns against turning the head by hand while motor state is uncertain (D).

Software rail-off and torque-off are useful but are not the only stop. No tested physical stop exists yet.

The owner must confirm on the unit:

1. Which USB-C port is normally used, and whether the robot stays on when it is unplugged.
2. Whether holding the power button turns off **everything**, including the base (LEDs, servo holding force), and how long it takes.
3. Whether the button works with USB connected and while firmware is hung.
4. Whether the battery can be disconnected without damage, and whether it is healthy (no swelling, heat or smell).
5. That the power button is reachable without putting a hand in the head's path.

## 7. Measurements and open limits

| Quantity | Where | Note |
| --- | --- | --- |
| Servo rail voltage | Servo supply connector or a test point to be found | Multimeter; the only proof that the rail is off. **Not available**, see [trial sequence](history/H3-TRIAL-SEQUENCE.md) |
| Battery voltage and current | INA226 0x41 | Vendor uses it as a *battery* monitor. On USB it may miss servo current (I) |
| Input current | USB meter on the port in use | Covers USB operation. **Not available** |
| Servo load, current, voltage, temperature, position | Servo registers 56-70 | Needs the rail on, so stage 4 only |
| Case and servo temperature | External thermometer | |
| Reset reason, heap, I2C errors, loop delay | Companion telemetry | |

Still to agree, deliberately left without numbers:

- idle and moving current limits, and the current that triggers a stop;
- minimum battery voltage for motion;
- maximum temperature and run time;
- yaw and pitch range, speed and acceleration, based on measured end stops;
- maximum time from Stop to no motion, and to rail off;
- watchdog time, speaker volume cap, LED brightness cap.

Vendor values, including the 8.19 A INA226 scale and the servo ranges, are not safe limits.

## 8. Recovery

### Layout

| Region | Range |
| --- | --- |
| NVS | 0x9000-0xD000 |
| OTA metadata | 0xD000-0xF000; Companion tools write only 0xE000-0xF000 |
| OTA0, factory 1.6.2 | 0x20000-0x510000 |
| OTA1, Companion | 0x510000-0xA00000; H2.13 uses 0x510000-0x62F000 |
| Assets | 0xA00000-0xE00000 |
| Core dump | 0xE00000-0xE10000 |

### Artifacts (F, SHA256 recomputed 2026-12-22)

| Artifact | SHA256 |
| --- | --- |
| H2.12 full image, `C:` `H213-before-dpohf_iu/h212-live-full.bin` | `b568d637598c80dddfd21f7be74c19c89839916c39bbe867e796a7dd9100c845` |
| H2.12 app extent, same folder | `716f12649816a56165de6c48e249e4cf9f9377a233394c96ec66488d31889d2b` |
| H2.12 metadata sector, same folder | `27d37171903e36378b7298a5917998c7282bb21a270484860a7e83f41a00a214` |
| H2.13 app, `D:` `KoKo-Temp/H213-effects-app.bin`, 1,174,992 bytes | `83c7699d59c8edf804207ff1b473717f2f0bcc9763a1d29d9904336b2bf11a7c` |
| H2.13 full VALID image (expected) | `0fc921f0eee299764f6a57627073a39111d691797f0dd94a57910dbfd91f90c9` |
| Pre-KoKo factory 1.6.2, `C:` `pre-koko-20261216-181133.bin` | `21e19e87280415bdccb0472f071c599fb8b105042f8b0c4afce2326494687016` |
| Older factory 1.5.1, `C:` `factory_backup.bin` | `e9c24d7df52a8f52712a37b482f91da2ed35009d154973d76bead4c48e63449f` |

- **H2.13 can be rebuilt exactly.** H2.12 full image + H2.13 app + VALID metadata, combined in memory, gives the expected VALID hash. No rebuild from source is needed.
- The receipt on `D:` records that the full VALID readback matched at acceptance.
- `factory_backup.bin` is **not** the state before Companion. It holds 1.5.1 with a different bootloader, NVS and assets. The matching baseline is `pre-koko-…`: its bootloader, partition table, NVS, OTA0 and assets equal the H2.12 image.
- Full images contain private device data. Keep them out of Git and chat.

### Existing tools

| Tool | Covers |
| --- | --- |
| `Deploy-H213-Effects.py` | H2.13 trial install (already used) and return from H2.13 to H2.12 |
| `Finalize-H213-Completed.py` | H2.13 acceptance (already used) |
| `Prepare-H213-ReadOnly.py` | Snapshot check of H2.12, before H2.13 |

They are historical and pinned to one transition. Do not run them for H3.

### Gaps

1. Partly resolved 2026-12-26: `firmware/tools/Restore-H213-From-H3.py` plans this return and is tested offline, including power loss at every step. Its device mode is locked in code until a separate review and owner approval. An interrupted return can still boot factory firmware. Since 2026-12-27 H3 goes to OTA0 and `Run-H3-Trial.py --restore` replaces it, see [trial sequence](history/H3-TRIAL-SEQUENCE.md).
2. Resolved 2026-12-22: the full H2.13 VALID image was rebuilt offline and stored in `KoKoBackup/H212-recovery-copy/h213-valid-full.bin` on `D:`. Its hash equals the expected VALID hash. It was not read from the unit.
3. **The existing restore refuses if anything outside its two ranges changed.** The installed SDK configuration enables core dumps to flash, so a crash in factory firmware could change 0xE00000 and block it. In the H3 link review image the core dump code calls the guarded flash functions, which deny the write; behavior during a real panic is unverified. Using more of OTA1 than H2.13 does, past 0x62F000, blocks it too.
4. **Rollback does not return to H2.13.** H3 would replace H2.13 in OTA1. The other valid metadata record selects OTA0, so a failed trial is expected to boot factory 1.6.2, which powers the servo rail (I). Factory firmware can also write NVS or assets, which the existing restore refuses too. A safer slot choice is proposed in [H3-TRIAL-SEQUENCE](history/H3-TRIAL-SEQUENCE.md).
5. Resolved 2026-12-22: the H2.12 recovery set has a hash-verified copy in the same `D:` folder. The pre-KoKo factory image still exists only on `C:`.
6. A full 16 MiB restore has never been tested. H2.8 proved only the app-and-metadata restore to H1.

## 9. Sign-off before stage 3

Owner:

- [ ] Section 6 answers recorded; a physical way to cut all power is tested.
- [ ] Clear area, owner present, power control in reach.
- [ ] Exact stage 2 artifact and its trial approved separately.
- [ ] Section 7 limits agreed for the features to be tested.
- [ ] Camera approval given separately, including what happens to frames.

Engineering:

- [x] H2.13 VALID image stored as a file with a verified hash (2026-12-22).
- [x] H3-to-H2.13 return tool tested offline on the real images (2026-12-27, author review only), including core dump, larger-app, and factory-changed NVS or assets cases.
- [x] Rollback behavior decided (2026-12-27): H3 goes to OTA0, a failed trial starts H2.13.
- [x] (build audit, 2026-12-27) Linked image contains no vendor HAL, BSP, M5Unified begin, servo UART or PY32 write path.
- [x] Stage 2 image ran with camera, audio, RGB, servos and head sensor unused; memory normal (2026-12-27). Reset reason is not reported by the firmware.
- [x] Servo rail reads: off after a restart with USB and after a cold start on battery (2026-12-27).
- [ ] No meter (owner, 2026-12-27): rail treated as possibly live; indirect signs recorded with the register reading "off".
- [x] Head sensor setup writes approved (owner, 2026-12-27), or the first pass labeled presence-only.
- [ ] Shared I2C has one owner, with bounded waits and visible errors.

Any open box means stage 3 does not start.
