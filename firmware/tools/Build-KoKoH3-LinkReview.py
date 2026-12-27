"""Build an inert H3 link review on D:. Never upload or retain an app image."""

import argparse
import bisect
import contextlib
import importlib.util
import ntpath
import os
from pathlib import Path, PureWindowsPath
import re
import shutil
import struct
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("h2_build", Path(__file__).with_name("Build-KoKoH2-LinkReview.py"))
base = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(base)
OTA_LIMIT = 5177344
PROBES = ("koko_h3_peripheral_probe", "koko_h3_head_probe")
PERIPHERALS = ("esp_camera_init", "i2c_new_master_bus")
WRAPPED = tuple("__wrap_" + name for name in base.WRAPS)
REQUIRED = PROBES + PERIPHERALS + ("esp_camera_deinit", "esp_camera_fb_get", "esp_camera_fb_return")
SETUP, LOOP, LOOP_TASK = "_Z5setupv", "_Z4loopv", "_Z8loopTaskPv"
STARTUP_TABLES = (("__preinit_array_start", "__init_array_end", 4),
                  ("_esp_sys_init_fn_start", "_esp_sys_init_fn_end", 8))
LIMITS = ("Limits: static evidence only. Calls through registers, vtables or callbacks have no known target; "
          "ROM and SDK direct-register writes are not modelled. Reachability follows direct calls, jumps and "
          "l32r literals only, and can miss edges in functions with undecoded data. "
          "Flash isolation and runtime behavior remain unverified.")
FUNCTION = re.compile(r"^([0-9a-f]+) <(.+)>:$")
INSTRUCTION = re.compile(r"^\s*([0-9a-f]+):\t([0-9a-f ]+)\t(\S+)(?:\t(.*))?$")
MAP_INPUT = re.compile(r"^(?: \.\S+)?[ \t]+0x([0-9a-f]+)[ \t]+0x([0-9a-f]+) (.+)$", re.M)


def common_parent(arduino: PureWindowsPath, scratch: PureWindowsPath) -> PureWindowsPath:
    if any(path.drive.upper() != "D:" for path in (arduino, scratch)):
        raise RuntimeError("ArduinoCLI and scratch must both resolve to D:")
    return PureWindowsPath(ntpath.commonpath((str(arduino), str(scratch))))


def mapped_paths(root: PureWindowsPath, arduino: PureWindowsPath,
                 scratch: PureWindowsPath) -> tuple[PureWindowsPath, PureWindowsPath]:
    """Express both paths below the space-free root yielded by mapped_root."""
    parent = common_parent(arduino, scratch)
    paths = root / arduino.relative_to(parent), root / scratch.relative_to(parent)
    if any(char.isspace() for path in paths for char in str(path)):
        raise RuntimeError("Arduino Windows recipes require space-free tool and scratch paths below "
                           "their common parent. No settings were changed.")
    return paths


@contextlib.contextmanager
def fixed_stage(scratch: Path):
    """A fixed name keeps debug paths, and therefore the ELF hash, repeatable."""
    stage = scratch / "h3-link-build"
    try:
        stage.mkdir()
    except FileExistsError:
        raise RuntimeError(f"Another or interrupted build owns {stage.name} in the scratch directory") from None
    try:
        yield stage
    finally:
        shutil.rmtree(stage)


def audit_symbols(symbols: str) -> None:
    """Require the review roots and reject any unwrapped flash or NVS writer."""
    defined = {line.split()[-1] for line in symbols.splitlines() if line.split()}
    missing = [name for name in REQUIRED + WRAPPED if name not in defined]
    if missing:
        raise RuntimeError("Missing linked symbols: " + ", ".join(missing))
    unwrapped = [name for name in base.WRAPS if name in defined]
    if unwrapped:
        raise RuntimeError("Unwrapped write API in linked image: " + ", ".join(unwrapped))


def symbol_table(symbols: str) -> dict[str, int]:
    rows = (line.split() for line in symbols.splitlines())
    return {row[2]: int(row[0], 16) for row in rows if len(row) == 3}


def loaded_sections(elf: bytes) -> list[tuple[str, int, bytes, bool]]:
    """Return (name, address, data, executable) for allocated ELF32 sections with contents."""
    if elf[:6] != b"\x7fELF\x01\x01" or struct.unpack_from("<H", elf, 18)[0] != 94:
        raise RuntimeError("Not a little-endian Xtensa ELF32")
    table, = struct.unpack_from("<I", elf, 32)
    size, count, names = struct.unpack_from("<HHH", elf, 46)
    headers = [struct.unpack_from("<6I", elf, table + index * size) for index in range(count)]
    result = []
    for name, kind, flags, address, offset, length in headers:
        if flags & 2 and kind != 8 and length:
            start = headers[names][4] + name
            label = elf[start:elf.index(b"\0", start)].decode()
            result.append((label, address, elf[offset:offset + length], bool(flags & 4)))
    return result


def raw_references(sections, targets: set[int]) -> tuple[dict, dict]:
    """Find call encodings and aligned pointer words without trusting objdump alignment."""
    calls, words = {}, {}
    for name, start, data, executable in sections:
        # Unwind tables list every function start and are not executable references.
        for offset in range(-start % 4, len(data) - 3 if name != ".eh_frame" else 0, 4):
            value = int.from_bytes(data[offset:offset + 4], "little")
            if value in targets:
                words.setdefault(value, set()).add(start + offset)
        for offset in range(len(data) - 2 if executable else 0):
            if data[offset] & 15 == 5:
                word = int.from_bytes(data[offset:offset + 3], "little") >> 6
                pc = start + offset
                value = (pc & ~3) + 4 + 4 * (word - (1 << 18) if word >> 17 else word)
                if value in targets:
                    calls.setdefault(value, set()).add(pc)
    return calls, words


class Disassembly:
    """Direct edges from GNU objdump text; literal targets come from l32r annotations."""

    def __init__(self, text: str):
        self.bodies, self.names, self.edges, self.interior = {}, {}, [], {}
        self.broken = {}  # function: first address that is not an instruction
        self.counts = dict.fromkeys(("call", "callx", "l32r", "l32r_unresolved"), 0)
        owner = None
        for line in text.splitlines():
            if match := FUNCTION.match(line):
                owner = int(match[1], 16)
                self.names[owner] = match[2]
                self.bodies[owner] = []
            elif owner is not None and (match := INSTRUCTION.match(line)):
                pc, op = int(match[1], 16), match[3]
                if op not in (".byte", "ill"):
                    for offset in range(1, len(match[2].replace(" ", "")) // 2):
                        self.interior[pc + offset] = owner
                if op in (".byte", "ill"):
                    self.broken.setdefault(owner, pc)
                self.add(owner, pc, op, match[4] or "")

    def add(self, owner: int, pc: int, op: str, operands: str) -> None:
        self.bodies[owner].append(op)
        target = None
        if op.startswith("callx"):
            self.counts["callx"] += 1
        elif op.startswith("call") or op == "j":
            target = re.match(r"([0-9a-f]+)\b", operands)
            self.counts["call"] += op != "j"
        elif op == "l32r":
            target = re.search(r"\(([0-9a-f]+)\b", operands)
            self.counts["l32r" if target else "l32r_unresolved"] += 1
        if target:
            self.edges.append((owner, pc, op, int(target[1], 16)))

    def callers(self, target: int) -> list[tuple[int, int, str]]:
        return [(owner, pc, op) for owner, pc, op, value in self.edges if value == target]

    def garbled(self) -> set[int]:
        """Functions with jump-table data decoded as code; their l32r targets may be coincidences."""
        result = set()
        for owner, body in self.bodies.items():
            while body and body[-1] in (".byte", "ill"):
                body = body[:-1]  # Alignment padding after the function.
            if ".byte" in body:
                result.add(owner)
        return result

    def reachable(self, roots) -> dict[int, int | None]:
        """Map each reachable function to the function it was first reached from."""
        graph, garbled = {}, self.garbled()
        for owner, _, op, target in self.edges:
            if target in self.bodies and not (op == "l32r" and owner in garbled):
                graph.setdefault(owner, []).append(target)
        seen = dict.fromkeys(roots)
        pending = list(seen)
        for node in pending:
            for target in graph.get(node, ()):
                if target not in seen:
                    seen[target] = node
                    pending.append(target)
        return seen

UNDECODED = re.compile(r"^[0-9a-f]+:\t[0-9a-f]{8} \t?$", re.M)


def undecoded_words(text: str) -> int:
    """objdump prints plain words where it takes code for data."""
    return len(UNDECODED.findall(text))


def disassemble(tools: Path, elf: Path, stage: Path) -> str:
    # With its Xtensa property tables objdump takes most of the image for data.
    plain = stage / "plain.elf"
    base.run([tools / "xtensa-esp32s3-elf-objcopy.exe", "--remove-section=.xt.prop", "--remove-section=.xt.lit", elf, plain])
    # The generic esp objdump misdecodes some S3 instructions.
    return base.run([tools / "xtensa-esp32s3-elf-objdump.exe", "-d", plain])


def project_ranges(mapping: str) -> list[tuple[int, int]]:
    """Address ranges contributed by sketch objects, from the GNU linker map."""
    return sorted((int(m[1], 16), int(m[1], 16) + int(m[2], 16)) for m in MAP_INPUT.finditer(mapping)
                  if int(m[1], 16) and int(m[2], 16) and re.search(r"[\\/]build[\\/]sketch[\\/]", m[3]))


def startup_entries(sections, symbols: dict[str, int]) -> list[int]:
    """Read function pointers the startup code calls: C++ constructors and ESP-IDF init records."""
    result = []
    for first, last, stride in STARTUP_TABLES:
        start, end = symbols[first], symbols[last]
        data = next((data[start - address:end - address] for _, address, data, _ in sections
                     if address <= start < end <= address + len(data)), None)
        if data is None:
            raise RuntimeError("Startup table not found: " + first)
        result += [struct.unpack_from("<I", data, offset)[0] for offset in range(0, len(data), stride)]
    return [value for value in result if value not in (0, 0xffffffff)]


def audit_image(text: str, symbols: dict[str, int], sections, mapping: str) -> tuple[list[str], list[str]]:
    """Return report lines and inertness failures."""
    needed = REQUIRED + WRAPPED + (SETUP, LOOP, LOOP_TASK, "app_main") + tuple(
        name for table in STARTUP_TABLES for name in table[:2])
    if missing := [name for name in needed if name not in symbols]:
        raise RuntimeError("Audit symbols missing: " + ", ".join(missing))
    code, project = Disassembly(text), project_ranges(mapping)
    raw_calls, words = raw_references(sections, {symbols[name] for name in PROBES + PERIPHERALS + WRAPPED})
    lines, failures = [f"Decoded edges: {code.counts}"], []

    def is_project(address: int) -> bool:
        index = bisect.bisect_right(project, (address, float("inf"))) - 1
        return index >= 0 and address < project[index][1]

    def label(address: int) -> str:
        return code.names.get(address, hex(address))

    def paths(seen: dict, hits) -> str:
        result = []
        for node in sorted(hits, key=label):
            path = [node]
            while seen[path[-1]] is not None:
                path.append(seen[path[-1]])
            result.append(" <- ".join(map(label, path)))
        return "; ".join(result)

    # Known edges must be visible, otherwise every absence below would be vacuous.
    calls = {(owner, target) for owner, _, op, target in code.edges if op.startswith("call")}
    literals = {(owner, target) for owner, _, op, target in code.edges if op == "l32r"}
    task = symbols[LOOP_TASK]
    controls = {
        "loopTask calls setup": (task, symbols[SETUP]) in calls,
        "loopTask calls loop": (task, symbols[LOOP]) in calls,
        "app_main loads loopTask literal": (symbols["app_main"], task) in literals,
        "probe reaches esp_camera_init": symbols["esp_camera_init"] in code.reachable([symbols[PROBES[0]]]),
        "callx decoded": code.counts["callx"] > 0,
        "raw scan finds esp_camera_init call": bool(raw_calls.get(symbols["esp_camera_init"])),
        "probe attributed to project object": is_project(symbols[PROBES[0]]),
        "setup attributed to project object": is_project(symbols[SETUP]),
    }
    failures += ["Parser control failed: " + name for name, passed in controls.items() if not passed]
    if count := undecoded_words(text):
        failures.append(f"Parser control failed: {count} words were not disassembled")

    for name in (SETUP, LOOP):
        body = code.bodies.get(symbols[name], [])
        if "entry" not in body or not any(op.startswith("ret") for op in body):
            failures.append(name + " body not decoded")
        if active := [op for op in body if op not in ("entry", "retw", "retw.n", "nop", "nop.n", "ill")]:
            failures.append(f"{name} is not inert: {', '.join(active)}")

    probe_addresses = {symbols[name] for name in PROBES}
    garbled = code.garbled() | {None}
    for name in PROBES + PERIPHERALS + WRAPPED:
        target = symbols[name]
        found = code.callers(target)
        decoded = {pc for _, pc, op in found if op.startswith("call")}
        extra = raw_calls.get(target, set()) - decoded
        # Bytes that start inside an instruction of a cleanly decoded function are never executed as a call.
        inside = sorted(pc for pc in extra if code.interior.get(pc) not in garbled)
        unattributed = sorted(extra - set(inside))
        pointers = sorted(words.get(target, ()))
        lines.append(f"{name}: " + ("; ".join(f"{label(owner)} @{pc:08x} {op}" for owner, pc, op in found)
                                    or "no direct reference"))
        if inside:
            lines.append("  coincidental bytes inside decoded instructions: " + ", ".join(map(hex, inside)))
        if unattributed:
            lines.append("  call-like bytes outside decoded calls: " + ", ".join(map(hex, unattributed)))
        if pointers:
            lines.append("  pointer words: " + ", ".join(map(hex, pointers)))
        if name in PROBES:
            outside = [label(owner) for owner, _, _ in found if owner not in probe_addresses]
            if outside or unattributed or pointers:
                failures.append(f"{name} is referenced outside the probes: " +
                                ", ".join(outside + [hex(value) for value in unattributed + pointers]))

    entries = startup_entries(sections, symbols)
    if not entries:
        failures.append("Parser control failed: startup tables are empty")
    lines.append("Static constructors and init records: " + ", ".join(
        label(value) + (" [PROJECT]" if is_project(value) else "") for value in entries))
    forbidden = {symbols[name] for name in PROBES + PERIPHERALS}
    for value in entries:
        if value not in code.bodies:
            failures.append(f"Startup entry {hex(value)} was not decoded")
        seen = code.reachable([value])
        if hits := [node for node in seen if node in forbidden or is_project(node)]:
            failures.append(f"Startup entry {label(value)} reaches " + paths(seen, hits))
    boot = code.reachable([symbols["app_main"], task])
    if hits := boot.keys() & forbidden:
        failures.append("Arduino startup reaches " + paths(boot, hits))
    lines.append("Project functions reachable from app_main/loopTask: " +
                 (", ".join(sorted(label(node) for node in boot if is_project(node))) or "none"))
    lines.append("Functions with undecoded data, l32r edges not followed: " +
                 ", ".join(sorted(map(label, code.garbled()))))
    lines.append(LIMITS)
    return lines, failures


def audit_artifacts(app_bytes: int, partition_hash: str) -> list[str]:
    failures = []
    if not 0 < app_bytes <= OTA_LIMIT:
        failures.append(f"App size {app_bytes} is outside the OTA slot limit {OTA_LIMIT}")
    if partition_hash != base.PARTITION_HASH:
        failures.append("Partition table hash mismatch: " + partition_hash)
    return failures


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=ROOT.parent.parent / "ArduinoCLI")
    parser.add_argument("--scratch", type=Path, default=ROOT.parent / "KoKo-Temp")
    args = parser.parse_args()
    if os.name != "nt":
        raise RuntimeError("Run on the existing Windows D: installation")
    arduino, scratch = args.arduino.resolve(), args.scratch.resolve()
    parent = Path(common_parent(arduino, scratch))
    if not arduino.is_dir():
        raise RuntimeError("Existing ArduinoCLI installation missing")
    scratch.mkdir(exist_ok=True)
    # Reuses or temporarily creates a subst drive when the parent contains spaces.
    with base.mapped_root(parent) as root:
        build_review(*map(Path, mapped_paths(root, arduino, scratch)))


def build_review(arduino: Path, scratch: Path) -> None:
    sdk = arduino / "data/packages/esp32/tools/esp32s3-libs/4.0.0"
    for path, digest in {
        sdk / "dio_qspi/include/sdkconfig.h": base.SDK_HASH,
        arduino / "sketchbook/libraries/M5GFX/src/lgfx/v1/platforms/esp32/common.inl":
            "f366ff4c563a345ed16e11b1e4665cbf4d1fdaf563b0a1e487f97dca48c2860a",
    }.items():
        if base.read_hash(path) != digest:
            raise RuntimeError("Toolchain changed: " + str(path))
    # Camera archive identity is checked by the existing SDK inventory.
    spec = importlib.util.spec_from_file_location("inventory", ROOT / "firmware/tools/Inspect-KoKoH3-Sdk.py")
    inventory = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(inventory)
    if not inventory.inspect(arduino)["passed"]:
        raise RuntimeError("Camera SDK inventory changed")
    with fixed_stage(scratch) as stage:
        name = "KoKoH3LinkReview"
        sketch = stage / name
        source = sketch / "src"
        source.mkdir(parents=True)
        (sketch / (name + ".ino")).write_text("void setup() {}\nvoid loop() {}\n", encoding="utf-8")
        shutil.copyfile(ROOT / "firmware/KoKoH1/partitions.csv", sketch / "partitions.csv")
        for path in (ROOT / "firmware/h3-review").iterdir():
            if path.suffix in (".hpp", ".cpp"):
                shutil.copyfile(path, source / path.name)
        shutil.copyfile(ROOT / "firmware/radio-review/RadioFlashGuard.cpp", source / "RadioFlashGuard.cpp")
        # The dead proxy keeps the CLI from fetching packages during a review.
        # SOURCE_DATE_EPOCH fixes __DATE__ and __TIME__ in the Arduino core.
        env = dict(os.environ, TEMP=str(stage), TMP=str(stage), SOURCE_DATE_EPOCH="1767225600",
                   ARDUINO_NETWORK_PROXY="http://127.0.0.1:9",
                   ARDUINO_DIRECTORIES_DATA=str(arduino / "data"),
                   ARDUINO_DIRECTORIES_DOWNLOADS=str(arduino / "downloads"),
                   ARDUINO_DIRECTORIES_USER=str(arduino / "sketchbook"),
                   ARDUINO_BUILD_CACHE_PATH=str(stage / "cache"))
        cli = [str(arduino / "arduino-cli.exe"), "--config-file", str(arduino / "koko-arduino-cli.yaml")]
        flags = " ".join([f"-Wl,--wrap={name} -Wl,--undefined=__wrap_{name}" for name in base.WRAPS] +
                         ["-Wl,--undefined=" + probe for probe in PROBES])
        build = stage / "build"
        report, evidence = scratch / "H3-link-review.txt", scratch / "H3-link-evidence.zip"
        # A failed build must not leave an older PASS beside it.
        report.unlink(missing_ok=True)
        evidence.unlink(missing_ok=True)
        subprocess.run(cli + ["compile", "--clean", "--fqbn", base.FQBN, "--build-property",
                              "compiler.c.elf.extra_flags=" + flags, "--build-path", str(build), str(sketch)],
                       env=env, check=True)
        elf, mapfile, app, parts = (build / f"{name}.ino.{suffix}" for suffix in
                                    ("elf", "map", "bin", "partitions.bin"))
        for artifact in (elf, mapfile, app, parts):
            if not artifact.is_file():
                raise RuntimeError("Missing build artifact " + artifact.name)
        tools = base.find_gcc(arduino / "data/packages/esp32/tools").parent
        nm = tools / "xtensa-esp32s3-elf-nm.exe"
        symbols = base.run([nm, "--defined-only", elf])
        audit_symbols(symbols)
        lines, failures = audit_image(disassemble(tools, elf, stage), symbol_table(symbols),
                                      loaded_sections(elf.read_bytes()),
                                      mapfile.read_text(encoding="utf-8", errors="replace"))
        failures += audit_artifacts(app.stat().st_size, base.read_hash(parts))
        report.write_text("\n".join([
            "H3 inert link review: " + ("FAIL" if failures else "PASS"), *("FAIL " + item for item in failures),
            "FQBN: " + base.FQBN, f"App bytes: {app.stat().st_size} of {OTA_LIMIT}",
            "App SHA256: " + base.read_hash(app), "ELF SHA256: " + base.read_hash(elf),
            "Partitions SHA256: " + base.read_hash(parts), "Flags: " + flags,
            "Adapter, camera and guard symbols present; no unwrapped guarded write API.", *lines,
            "ELF, map and this report retained for review. No app image retained. Never deploy the ELF."]) + "\n",
            encoding="utf-8")
        with zipfile.ZipFile(evidence, "w", zipfile.ZIP_DEFLATED) as package:
            for artifact in (elf, mapfile, report):
                package.write(artifact, artifact.name)
        if failures:
            raise RuntimeError("Inertness audit failed: " + "; ".join(failures))
    print("PASS H3 inert link review; temporary build removed. No upload performed.", flush=True)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}")
