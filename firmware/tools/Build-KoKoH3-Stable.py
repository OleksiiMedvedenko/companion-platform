"""Build and audit the H3 stage 2 candidate for the target. Never uploads.

Builds twice on D: and requires the same app hash. Keeps the app image, ELF, map
and review in KoKo-Temp. The image is NOT APPROVED for flashing.
"""

import argparse
import bisect
import contextlib
import importlib.util
import os
from pathlib import Path
import re
import shutil
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("h3_link", Path(__file__).with_name("Build-KoKoH3-LinkReview.py"))
link = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(link)
base = link.base
LABEL = "H3 STAGE 2 CANDIDATE - NOT APPROVED"
NAME = "KoKoH3Stable"
STAGE = "h3-stage2-build"
STEM = "H3-stage2"
SDK_WRAPS = ("SCCB_Probe", "SCCB_Init")
RADIO_STOP = "koko_radio_stop"  # waits for the media task first
WRAPPED = link.WRAPPED
RADIO_SOURCES = ("NetworkWorker.cpp", "RadioFlashGuard.cpp", "RadioStation.cpp", "TlsDateReview.cpp", "TlsWebSocket.cpp")
SLOT_REVIEW = "_ZN4koko2h312inspectSlotsEv"
OLD_SLOT_REVIEW = "_ZN4koko2h110inspectOtaEv"
SETUP, LOOP, TASK = link.SETUP, link.LOOP, link.LOOP_TASK

H3 = "_ZN4koko2h3"
RAIL_BEFORE = H3 + "21readRailBeforeDisplay"
RAIL_AFTER = H3 + "20readRailAfterDisplay"
DEVICE_READ = H3 + "14InternalDevice4readEhRh"
DEVICE_ATTACH = H3 + "14InternalDevice6attachE"
DEVICE_WRITE = H3 + "14InternalDevice5writeEhh"
HEAD_WRITE = H3 + "7HeadBus14write_registerEhh"
MOTOR_WRITE = H3 + "8MotorBus14write_registerEhh"
HEAD_CUT = H3 + "12cutHeadPowerERNS0_13SharedBusGateE"
SERVO_START = H3 + "13startHeadMoveERNS0_13SharedBusGateERKNS0_8HeadPathE"
BOARD_HEAD = rf"{H3}12_GLOBAL__N_1"
SERVO_UART = ("uart_driver_install", "uart_driver_delete", "_uart_set_pin6", "uart_write_bytes", "uart_read_bytes")
HEAD_SETUP = H3 + "9HeadTouch5setupEm"
HEAD_STEP = H3 + "11HeadControl4stepEmbbRNS0_14HeadTouchEventE"
M5_INIT = r"_ZN4lgfx2v13i2c4initEi"
CAMERA_RUN = r"_ZN4koko2h312_GLOBAL__N_1L?3runEPv"
WORKER = r"^_ZN12_GLOBAL__N_1L?6workerEPv$"
CAMERA = ("esp_camera_init", "esp_camera_deinit", "esp_camera_fb_get", "esp_camera_fb_return")
SECURITY = ("mbedtls_ssl_conf_authmode", "mbedtls_ssl_conf_verify", "mbedtls_ssl_set_hostname", "mbedtls_ssl_get_verify_result",
            "mbedtls_ssl_conf_ca_chain", "koko_tls_date_review")

# Nothing of these families may be linked: vendor servo library, HAL/BSP, M5Unified, audio, RGB.
FORBIDDEN = re.compile(
    r"SCServo|SMS_STS|SCSCL|FTServo|ServoEasing|scs_?servo|dynamixel|"
    r"M5Unified|M5StackChan|StackChanBSP|^bsp_|\dHal(?:Servo|Audio|Rgb|Motion)|"
    r"^i2s_(?:new_channel|channel_|driver_|write|read)|es7210|aw88298|"
    r"led_strip|neopixel|ws2812|^mcpwm_|"
    r"^esp_ota_(?:set_boot|begin|write|end)|^esp_partition_set_boot", re.I)
# Exact callers. A new caller must be reviewed here before it can ship.
CALLERS = {
    "esp_camera_init": rf"^{CAMERA_RUN}|^{H3}(?:12CameraWorker|13CameraSession|16SdkCameraAdapter|12_GLOBAL__N_111BoardCamera)",
    # Pictures of the live view, only in the camera task.
    "fmt2jpg_cb": rf"^(?:{CAMERA_RUN}|{H3}(?:12CameraWorker|13CameraSession|16SdkCameraAdapter|12_GLOBAL__N_111BoardCamera))",
    "i2c_new_master_bus": rf"^(?:{M5_INIT}|{RAIL_BEFORE})",
    "i2c_del_master_bus": rf"^(?:_ZN4lgfx2v13i2c|{RAIL_BEFORE}|SCCB_Deinit$)",
    "i2c_master_transmit": rf"^(?:{DEVICE_WRITE}$|SCCB_(?:Read|Write|Write16)$)",
    # Every other way to move data or to reach a device through the IDF driver.
    "i2c_master_receive": r"^SCCB_Read$",
    "i2c_master_transmit_receive": rf"^(?:{DEVICE_READ}$|SCCB_(?:Read|Read16)$)",
    "i2c_master_multi_buffer_transmit": r"^i2c_master_transmit$",
    "i2c_master_execute_defined_operations": r"^$",
    "i2c_master_probe": r"^SCCB_Probe$",
    "i2c_master_bus_add_device": rf"^(?:{DEVICE_ATTACH}|SCCB_Install_Device$)",
    "i2c_device_change_address": r"^$",
    DEVICE_WRITE: rf"^(?:{HEAD_WRITE}|{MOTOR_WRITE})$",
    HEAD_WRITE: r"^$",
    MOTOR_WRITE: r"^$",
    HEAD_CUT: rf"^{SETUP}$",
    SERVO_START: rf"^{LOOP}$",
    **{name: rf"^{BOARD_HEAD}" for name in SERVO_UART},
    "uart_driver_delete": rf"^(?:{BOARD_HEAD}|uart_driver_install$)",  # its own error path
    HEAD_SETUP: rf"^{re.escape(HEAD_STEP)}$",
    HEAD_STEP: rf"^{LOOP}$",
    # Both connections must take the verifying setup. Nothing may relax it.
    "mbedtls_ssl_conf_authmode": r"^koko_tls_date_review$",
    "mbedtls_ssl_conf_verify": r"^koko_tls_date_review$",
    # RadioStation.cpp calls it directly only to clean up a failed start.
    RADIO_STOP: rf"^(?:__wrap_{RADIO_STOP}|koko_radio_start)$",
    "__wrap_" + RADIO_STOP: WORKER,
    SLOT_REVIEW: rf"^{SETUP}$",
    RAIL_BEFORE: rf"^{SETUP}$",
    RAIL_AFTER: rf"^{SETUP}$",
}
# Arduino core and M5GFX leftovers, also in H2.13. Only these library callers.
LEFTOVERS = {
    "rgbLedWrite": r"^__digitalWrite$",
    "rgbLedWriteOrdered": r"^rgbLedWrite$",
    "rmt_new_tx_channel": r"^rmtInit$",
    "ledcWrite": r"^_ZN4lgfx2v19Light_PWM",
    "esp_ota_mark_app_valid_cancel_rollback": r"^initArduino$",
}
CAMERA_ONLY = ("esp_camera_init", "fmt2jpg_cb", "i2c_master_receive", "i2c_master_probe")
# SCCB_Init would create a second bus. __wrap_SCCB_Init replaces it.
# inspectOta accepts the old slot layout, where a failed trial starts factory firmware.
ABSENT = ("SCCB_Init", OLD_SLOT_REVIEW)
M5_WRITES = re.compile(r"^_ZN4lgfx2v13i2c(?:13writeRegister|14writeRegister8|10writeBytes|16beginTransaction|19transactionWrite)")
LIMITS = link.LIMITS


@contextlib.contextmanager
def fixed_stage(scratch: Path):
    stage = scratch / STAGE
    try:
        stage.mkdir()
    except FileExistsError:
        raise RuntimeError(f"Another or interrupted build owns {stage.name} in the scratch directory") from None
    try:
        yield stage
    finally:
        shutil.rmtree(stage)


def stage_sources(firmware: Path, sketch: Path, camera: bool) -> None:
    """Same layout as H2.13: .cpp files flat in src, headers in their own folders."""
    source = sketch / "src"
    source.mkdir(parents=True)
    (sketch / (NAME + ".ino")).write_text("// Compile only. Deployment requires separate review and explicit approval.\n",
                                          encoding="utf-8")
    shutil.copyfile(firmware / "KoKoH1/partitions.csv", sketch / "partitions.csv")
    flat = [firmware / "radio-review" / name for name in RADIO_SOURCES]
    flat += sorted((firmware / "radio-review").glob("*.hpp")) + sorted((firmware / "h3-stable").glob("*.cpp"))
    flat += [firmware / "h2-stable/StableLifecycle.hpp", firmware / "h3-stable/StableTasks.hpp"]
    for path in flat:
        shutil.copyfile(path, source / path.name)
    for relative in ("KoKoH1/src", "device", "h3-review", "h3-stable"):
        folder = source / relative
        folder.mkdir(parents=True)
        for header in sorted((firmware / relative).glob("*.hpp")):
            if header.name not in ("DeviceProfile.hpp", "StableTasks.hpp"):
                shutil.copyfile(header, folder / header.name)
    profile = (firmware / "h3-stable/DeviceProfile.hpp").read_text(encoding="utf-8")
    (source / "device/DeviceProfile.hpp").write_text(
        profile.rstrip("\n") + f"\n#define KOKO_H3_CAMERA {int(camera)}\n", encoding="utf-8", newline="\n")


# The compiled code holds addresses only as data, so they are checked in the source.
# Only these files may move the head.
MOVING = re.compile(r"\bservo_goal\s*\(|\bservo_torque\s*\((?!servo, false\))|\bHeadDrive\s*[({]|\bHeadIo\b")
MOVERS = ("ServoWire.hpp", "HeadDrive.hpp", "HeadTask.cpp")
ADDRESSES = {"rail_py32_address": 0x6F, "rail_aw9523_address": 0x58, "head_sensor_address": 0x68, "gc0308Address": 0x21}


def audit_addresses(source: Path) -> list[str]:
    """Exact I2C addresses and the only places that may open a device."""
    failures, values, devices, opened = [], {}, [], []
    for path in sorted(source.rglob("*")):
        if path.suffix not in (".hpp", ".cpp"):
            continue
        text = re.sub(r"//.*", "", path.read_text(encoding="utf-8"))
        if path.name not in MOVERS and (found := MOVING.findall(text)):
            failures.append(f"{path.name} can move the head: {found}")
        for name, value in re.findall(r"\b(\w+)\s*=\s*(0x[0-9a-fA-F]+|\d+)\s*;", text):
            if name in ADDRESSES:
                values.setdefault(name, set()).add(int(value, 0))
        for line in re.findall(r"\bInternalDevice\s+(\w+\s*\{[^;]*);", text):
            devices += re.findall(r"\{\s*(\w*)\s*\}", line)
        opened += [path.name] * (len(re.findall(r"\bi2c_master_bus_add_device\s*\(", text)))
        opened += [path.name + ":" + item.strip() for item in re.findall(r"\bdevice_address\s*=\s*([^;]+);", text)]
    if values != {name: {value} for name, value in ADDRESSES.items()}:
        failures.append(f"I2C addresses changed: {values}")
    if sorted(devices) != ["head_sensor_address", "rail_aw9523_address", "rail_py32_address", "rail_py32_address"]:
        failures.append(f"I2C devices changed: {devices}")
    if sorted(opened) != ["InternalBus.cpp", "InternalBus.cpp:address_"]:
        failures.append(f"I2C devices are opened elsewhere: {opened}")
    return failures


def audit_names(symbols: dict[str, int], camera: bool) -> list[str]:
    """Presence and absence of linked symbols."""
    failures = []
    required = [*WRAPPED, *SECURITY, SETUP, LOOP, TASK, DEVICE_WRITE, HEAD_WRITE, MOTOR_WRITE, HEAD_CUT, SERVO_START, *SERVO_UART, HEAD_SETUP, HEAD_STEP, "i2c_new_master_bus", RADIO_STOP, "__wrap_" + RADIO_STOP, SLOT_REVIEW]
    if camera:
        required += [*CAMERA, *("__wrap_" + name for name in SDK_WRAPS)]
    if missing := [name for name in required if name not in symbols]:
        failures.append("Missing linked symbols: " + ", ".join(missing))
    if unwrapped := [name for name in base.WRAPS if name in symbols]:
        failures.append("Unwrapped write API in linked image: " + ", ".join(unwrapped))
    absent = ABSENT if camera else ABSENT + CAMERA
    if present := [name for name in absent if name in symbols]:
        failures.append("Symbols that must not be linked: " + ", ".join(present))
    if hits := sorted(name for name in symbols if FORBIDDEN.search(name)):
        failures.append("Forbidden hardware code linked: " + ", ".join(hits))
    return failures


def symbol_ends(nm: str) -> dict[int, int]:
    """End of each function from `nm -S`, for symbols that have a size."""
    ends = {}
    for address, size in re.findall(r"^([0-9a-f]{8}) ([0-9a-f]{8}) [tTwW] ", nm, re.M):
        start = int(address, 16)
        ends[start] = max(ends.get(start, 0), start + int(size, 16))
    return ends


def cross_references(mapping: str, names) -> dict[str, set[str]]:
    """Objects that define or name each symbol, from the linker's cross reference table. Local symbols are not in it."""
    result, current = {}, None
    for line in mapping.partition("\nCross Reference Table\n")[2].splitlines():
        if match := re.match(r"(\S+)(?:\s+(\S.*))?$", line):
            current = result.setdefault(match[1], set()) if match[1] in names else None
            if current is not None and match[2]:
                current.add(match[2].strip().replace("\\", "/"))
        elif current is not None and line.strip():
            current.add(line.strip().replace("\\", "/"))
    return result


def object_at(mapping: str, address: int) -> str | None:
    """The linked object that an address came from."""
    found = {m[3].strip().replace("\\", "/") for m in link.MAP_INPUT.finditer(mapping) if 0 < int(m[1], 16) <= address < int(m[1], 16) + int(m[2], 16)}
    return found.pop() if len(found) == 1 else None


def audit_calls(text: str, symbols: dict[str, int], sections, mapping: str, camera: bool, ends: dict[int, int] | None = None) -> tuple[list[str], list[str]]:
    code, project = link.Disassembly(text), link.project_ranges(mapping)
    targets = {name: address for name, address in symbols.items()
               if name in CALLERS or name in LEFTOVERS or name in WRAPPED or any(name.startswith(key) for key in (RAIL_BEFORE, RAIL_AFTER))}
    raw_calls, words = link.raw_references(sections, set(targets.values()))
    garbled = code.garbled() | {None}
    lines, failures = [f"Decoded edges: {code.counts}"], []

    def is_project(address: int) -> bool:
        index = bisect.bisect_right(project, (address, float("inf"))) - 1
        return index >= 0 and address < project[index][1]

    def past(owner: int | None, address: int) -> bool:
        return address >= (ends or {}).get(owner, 1 << 32)

    def label(address: int) -> str:
        return code.names.get(address, hex(address))

    # Without these known edges every absence below would be vacuous.
    calls = {(owner, target) for owner, _, op, target in code.edges if op.startswith("call")}
    task = symbols.get(TASK)
    for name in (SETUP, LOOP):
        if (task, symbols.get(name)) not in calls:
            failures.append("Parser control failed: loopTask calls " + name)
        if not is_project(symbols.get(name, 0)):
            failures.append("Parser control failed: project object " + name)
    if not code.counts["callx"]:
        failures.append("Parser control failed: callx decoded")
    if undecoded := link.undecoded_words(text):
        failures.append(f"Parser control failed: {undecoded} words were not disassembled")

    for name in sorted(targets, key=lambda item: (item in WRAPPED, item)):
        target = targets[name]
        # Constants after a function's end can look like a load of any nearby literal or like a call.
        # call0 cannot call these windowed functions, so there it is a constant. Other calls still count.
        found = [(owner, pc, op) for owner, pc, op in code.callers(target)
                 if op not in ("l32r", "call0") or not past(owner, pc)]
        decoded = {pc for _, pc, _ in code.callers(target)}
        # Code is decoded from the function's start, so it is reliable up to the first
        # undecodable byte. Bytes inside an instruction before that are not a call.
        extra = sorted(pc for pc in raw_calls.get(target, set()) - decoded
                       if code.interior.get(pc) in garbled and pc > code.broken.get(code.interior.get(pc), 0)
                       and not past(code.interior.get(pc), pc))
        # A prebuilt object that never names the symbol has no relocation to it, so its bytes only look like a call.
        if extra and not name.startswith("__wrap_") and "__wrap_" + name not in symbols and (users := cross_references(mapping, {name}).get(name)):
            alike = [pc for pc in extra if not is_project(pc) and (source := object_at(mapping, pc)) and source not in users]
            if alike:
                lines.append(f"{name}: coincidental bytes in objects that never name it: " + ", ".join(map(hex, alike)))
            extra = [pc for pc in extra if pc not in alike]
        literals = {pc for _, pc, op in found if op == "l32r"}
        lines.append(f"{name}: " + ("; ".join(f"{label(owner)} @{pc:08x} {op}" for owner, pc, op in found) or "no direct reference"))
        if extra:
            lines.append("  call-like bytes outside decoded calls: " + ", ".join(map(hex, extra)))
        if pointers := sorted(words.get(target, ())):
            lines.append("  pointer words: " + ", ".join(map(hex, pointers)))
        rule = LEFTOVERS.get(name) or CALLERS.get(name) or next((value for key, value in CALLERS.items() if name.startswith(key)), None)
        if rule is None:
            continue
        if bad := sorted({label(owner) for owner, _, _ in found if not re.search(rule, label(owner))}):
            failures.append(f"{name} has an unreviewed caller: " + ", ".join(bad))
        if extra:
            failures.append(f"{name} has unattributed call bytes: " + ", ".join(map(hex, extra)))
        # A virtual method owns exactly one vtable word. Nothing else may be called by pointer.
        allowed = 1 if name in (HEAD_WRITE, MOTOR_WRITE) else 0
        if len(pointers) > allowed and not literals:
            failures.append(f"{name} is referenced by pointer: " + ", ".join(map(hex, pointers)))
        if not found and name not in (HEAD_WRITE, MOTOR_WRITE) and name not in LEFTOVERS and (camera or name not in CAMERA_ONLY):
            failures.append(f"Parser control failed: no caller of {name}")

    writers = {address: name for name, address in symbols.items() if M5_WRITES.search(name)}
    if not writers:
        failures.append("Parser control failed: M5GFX I2C writers not found")
    owners = {owner for owner, _, _, target in code.edges if target in writers}
    lines.append("M5GFX I2C writers called from: " + ", ".join(sorted(map(label, owners))))
    if bad := sorted(label(owner) for owner in owners if is_project(owner)):
        failures.append("Project code writes I2C through M5GFX: " + ", ".join(bad))

    entries = link.startup_entries(sections, symbols)
    if not entries:
        failures.append("Parser control failed: startup tables are empty")
    danger = {targets[name] for name in targets if name in CALLERS}
    lines.append("Project startup entries: " + (", ".join(label(entry) for entry in entries if is_project(entry)) or "none"))
    for entry in entries:
        if entry not in code.bodies:
            failures.append(f"Startup entry {hex(entry)} was not decoded")
        if hits := sorted(label(node) for node in code.reachable([entry]) if node in danger):
            failures.append(f"Startup entry {label(entry)} reaches " + ", ".join(hits))
    lines.append("Functions with undecoded data, l32r edges not followed: " + ", ".join(sorted(map(label, code.garbled()))))
    lines.append(LIMITS)
    return lines, failures


def audit_builds(first: str, second: str, app_bytes: int, partition_hash: str) -> list[str]:
    failures = link.audit_artifacts(app_bytes, partition_hash)
    if first != second:
        failures.append(f"App is not reproducible: {first} and {second}")
    return failures


def static_memory(sections: str) -> dict[str, int]:
    """Section sizes from `objdump -h`, for the parts that take internal RAM."""
    rows = re.findall(r"^\s*\d+\s+(\.\S+)\s+([0-9a-f]{8})\s", sections, re.M)
    return {name: int(size, 16) for name, size in rows
            if name.startswith((".dram0", ".iram0", ".noinit", ".rtc")) and int(size, 16)}


def compile_once(arduino: Path, stage: Path, camera: bool, flags: str) -> Path:
    sketch, build = stage / NAME, stage / "build"
    stage_sources(ROOT / "firmware", sketch, camera)
    # Same hermetic environment as the link review: no network, fixed dates.
    env = dict(os.environ, TEMP=str(stage), TMP=str(stage), SOURCE_DATE_EPOCH="1767225600",
               ARDUINO_NETWORK_PROXY="http://127.0.0.1:9",
               ARDUINO_DIRECTORIES_DATA=str(arduino / "data"),
               ARDUINO_DIRECTORIES_DOWNLOADS=str(arduino / "downloads"),
               ARDUINO_DIRECTORIES_USER=str(arduino / "sketchbook"),
               ARDUINO_BUILD_CACHE_PATH=str(stage / "cache"))
    subprocess.run([str(arduino / "arduino-cli.exe"), "--config-file", str(arduino / "koko-arduino-cli.yaml"),
                    "compile", "--clean", "--fqbn", base.FQBN, "--build-property", "compiler.c.elf.extra_flags=" + flags,
                    "--build-path", str(build), str(sketch)], env=env, check=True)
    return build


def build_review(arduino: Path, scratch: Path, camera: bool) -> None:
    sdk = arduino / "data/packages/esp32/tools/esp32s3-libs/4.0.0"
    for path, digest in {
        sdk / "dio_qspi/include/sdkconfig.h": base.SDK_HASH,
        arduino / "sketchbook/libraries/M5GFX/src/lgfx/v1/platforms/esp32/common.inl":
            "f366ff4c563a345ed16e11b1e4665cbf4d1fdaf563b0a1e487f97dca48c2860a",
    }.items():
        if base.read_hash(path) != digest:
            raise RuntimeError("Toolchain changed: " + str(path))
    spec = importlib.util.spec_from_file_location("inventory", ROOT / "firmware/tools/Inspect-KoKoH3-Sdk.py")
    inventory = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(inventory)
    if not inventory.inspect(arduino)["passed"]:
        raise RuntimeError("Camera SDK inventory changed")
    stem = STEM if camera else STEM + "-no-camera"
    outputs = {kind: scratch / f"{stem}-{kind}" for kind in ("app.bin", "evidence.zip", "review.txt")}
    # A failed build must not leave an older image beside it.
    for path in outputs.values():
        path.unlink(missing_ok=True)
    flags = " ".join([f"-Wl,--wrap={name} -Wl,--undefined=__wrap_{name}" for name in base.WRAPS] +
                     [f"-Wl,--wrap={name}" for name in (RADIO_STOP, *(SDK_WRAPS if camera else ()))])
    with fixed_stage(scratch) as stage:
        build = compile_once(arduino, stage, camera, flags)
        first = base.read_hash(build / f"{NAME}.ino.bin")
    with fixed_stage(scratch) as stage:
        build = compile_once(arduino, stage, camera, flags)
        elf, mapfile, app, parts = (build / f"{NAME}.ino.{suffix}" for suffix in ("elf", "map", "bin", "partitions.bin"))
        for artifact in (elf, mapfile, app, parts):
            if not artifact.is_file():
                raise RuntimeError("Missing build artifact " + artifact.name)
        tools = base.find_gcc(arduino / "data/packages/esp32/tools").parent
        nm, objdump = (tools / f"xtensa-esp32s3-elf-{tool}.exe" for tool in ("nm", "objdump"))
        symbols = link.symbol_table(base.run([nm, "--defined-only", elf]))
        failures = audit_names(symbols, camera) + audit_addresses(stage / NAME / "src")
        lines, bad = audit_calls(link.disassemble(tools, elf, stage), symbols, link.loaded_sections(elf.read_bytes()),
                                 mapfile.read_text(encoding="utf-8", errors="replace"), camera, symbol_ends(base.run([nm, "-S", "--defined-only", elf])))
        failures += bad + audit_builds(first, base.read_hash(app), app.stat().st_size, base.read_hash(parts))
        memory = static_memory(base.run([objdump, "-h", elf]))
        report = stage / f"{stem}-review.txt"
        report.write_text("\n".join([
            LABEL, "Audit: " + ("FAIL" if failures else "PASS"), *("FAIL " + item for item in failures),
            f"Camera compiled in: {camera}", "FQBN: " + base.FQBN, f"App bytes: {app.stat().st_size} of {link.OTA_LIMIT}",
            f"App SHA256: {base.read_hash(app)} (two builds)", "ELF SHA256: " + base.read_hash(elf),
            "Partitions SHA256: " + base.read_hash(parts),
            "Static memory: " + ", ".join(f"{name}={size}" for name, size in memory.items()),
            "Flags: " + flags, *lines,
            "No bootloader, partition or merged image retained. No upload, no serial port."]) + "\n", encoding="utf-8")
        shutil.copyfile(report, outputs["review.txt"])
        with zipfile.ZipFile(outputs["evidence.zip"], "w", zipfile.ZIP_DEFLATED) as package:
            for artifact in (elf, mapfile, report):
                package.write(artifact, artifact.name)
        if failures:
            raise RuntimeError("Audit failed, no app image retained: " + "; ".join(failures))
        shutil.copyfile(app, outputs["app.bin"])
    print(f"PASS {LABEL}; see {outputs['review.txt'].name}. No upload performed.", flush=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=ROOT.parent.parent / "ArduinoCLI")
    parser.add_argument("--scratch", type=Path, default=ROOT.parent / "KoKo-Temp")
    parser.add_argument("--no-camera", action="store_true", help="Leave the camera out of the image and out of hello")
    args = parser.parse_args()
    if os.name != "nt":
        raise RuntimeError("Run on the existing Windows D: installation")
    arduino, scratch = args.arduino.resolve(), args.scratch.resolve()
    parent = Path(link.common_parent(arduino, scratch))
    if not arduino.is_dir():
        raise RuntimeError("Existing ArduinoCLI installation missing")
    scratch.mkdir(exist_ok=True)
    with base.mapped_root(parent) as root:
        build_review(*map(Path, link.mapped_paths(root, arduino, scratch)), camera=not args.no_camera)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}")
