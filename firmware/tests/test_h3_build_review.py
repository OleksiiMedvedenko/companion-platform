"""Test the inert link audit with synthetic toolchain text. No SDK, Windows or hardware."""

import importlib.util
from pathlib import Path, PureWindowsPath
import struct
import tempfile
import unittest

TOOL = Path(__file__).resolve().parents[1] / "tools/Build-KoKoH3-LinkReview.py"
SPEC = importlib.util.spec_from_file_location("h3_build", TOOL)
build = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(build)

SETUP, LOOP, TASK, MAIN = 0x42001000, 0x42001010, 0x42001100, 0x42001200
PROBE, HEAD, START = 0x42002000, 0x42002100, 0x42002200
CAMERA, I2C, CTOR, INIT = 0x42003000, 0x42003100, 0x42003200, 0x42003300
WRAP, TABLE, STRAY = 0x42004000, 0x3c000000, 0x42005000


def call8(pc, target):
    """Encode the windowed call the same way the target assembler does."""
    return ((((target - (pc & ~3) - 4) // 4) & 0x3ffff) << 6 | 0x25).to_bytes(3, "little")


class Image:
    """A minimal passing image; tests change one property at a time."""

    def __init__(self):
        self.symbols = {"_Z5setupv": SETUP, "_Z4loopv": LOOP, "_Z8loopTaskPv": TASK, "app_main": MAIN,
                        "koko_h3_peripheral_probe": PROBE, "koko_h3_head_probe": HEAD, "camera_start": START,
                        "esp_camera_init": CAMERA, "i2c_new_master_bus": I2C, "sdk_ctor": CTOR, "sdk_init": INIT,
                        "stray": STRAY, "__preinit_array_start": TABLE, "__init_array_end": TABLE + 4,
                        "_esp_sys_init_fn_start": TABLE + 8, "_esp_sys_init_fn_end": TABLE + 16}
        for index, name in enumerate(("esp_camera_deinit", "esp_camera_fb_get", "esp_camera_fb_return")):
            self.symbols[name] = 0x42003400 + 16 * index
        for index, name in enumerate(build.WRAPPED):
            self.symbols[name] = WRAP + 16 * index
        self.bodies = {address: ["entry\ta1, 32", "retw.n"] for address in self.symbols.values() if address >= SETUP}
        self.code = bytearray(0x6000)
        self.data = bytearray(struct.pack("<8I", CTOR, 0, INIT, 1, 0, 0, 0, 0))
        self.eh_frame = struct.pack("<2I", PROBE, HEAD)
        self.project = [(SETUP, 0x20), (PROBE, 0x300), (WRAP, 0x400)]
        self.call(TASK, SETUP)
        self.call(TASK, LOOP)
        self.literal(MAIN, TASK)
        self.call(PROBE, START)
        self.call(START, CAMERA)

    def add(self, owner, text):
        self.bodies[owner].insert(-1, text)

    def call(self, owner, target):
        pc = owner + 3 * (len(self.bodies[owner]) - 1)
        self.add(owner, f"call8\t{target:x} <target>")
        self.code[pc - 0x42000000:pc - 0x42000000 + 3] = call8(pc, target)

    def literal(self, owner, target):
        self.add(owner, f"l32r\ta8, 42000020 <_stext> ({target:x} <target>)")
        self.add(owner, "callx8\ta8")

    def audit(self):
        names = {address: name for name, address in self.symbols.items()}
        text = "Disassembly of section .flash.text:\n"
        for address, body in self.bodies.items():
            text += f"\n{address:08x} <{names[address]}>:\n"
            text += "".join(f"{address + 3 * index:x}:\t004136        \t{op}\n" for index, op in enumerate(body))
        mapping = "".join(f" .text.f\n                0x{address:x}       0x{size:x} "
                          f"K:\\Temp\\build\\sketch\\src\\a.cpp.o\n" for address, size in self.project)
        mapping += f" .text.sdk      0x{CTOR:x}       0x10 K:\\Temp\\build\\libraries\\M5GFX\\b.cpp.o\n"
        sections = [(".flash.text", 0x42000000, bytes(self.code), True),
                    (".flash.rodata", TABLE, bytes(self.data), False),
                    (".eh_frame", TABLE + 0x100, self.eh_frame, False)]
        return build.audit_image(text, self.symbols, sections, mapping)


class InertnessTests(unittest.TestCase):
    def setUp(self):
        self.image = Image()

    def failures(self, expected):
        failures = self.image.audit()[1]
        self.assertTrue(any(expected in item for item in failures), failures)

    def test_inert_image_passes_and_lists_callers(self):
        self.image.call(STRAY, I2C)
        self.image.literal(STRAY, WRAP + 16)
        lines, failures = self.image.audit()
        self.assertEqual(failures, [])
        report = "\n".join(lines)
        self.assertIn(f"esp_camera_init: camera_start @{START + 3:08x} call8", report)
        self.assertIn(f"i2c_new_master_bus: stray @{STRAY + 3:08x} call8", report)
        self.assertRegex(report, rf"{build.WRAPPED[1]}: stray @[0-9a-f]+ l32r")
        self.assertIn("Calls through registers", report)
        self.assertIn("ROM", report)

    def test_setup_and_loop_must_stay_empty(self):
        for owner, name in ((SETUP, "_Z5setupv"), (LOOP, "_Z4loopv")):
            for change in ("call", "literal"):
                with self.subTest(name=name, change=change):
                    self.image = Image()
                    getattr(self.image, change)(owner, CAMERA)
                    self.failures(name + " is not inert")

    def test_missing_setup_body_fails(self):
        self.image.bodies[SETUP] = []
        self.failures("_Z5setupv body not decoded")

    def test_probe_reference_by_call_literal_or_jump_fails(self):
        for name, target in (("koko_h3_peripheral_probe", PROBE), ("koko_h3_head_probe", HEAD)):
            for change in ("call", "literal", "jump"):
                with self.subTest(name=name, change=change):
                    self.image = Image()
                    if change == "jump":
                        self.image.add(STRAY, f"j\t{target:x} <{name}>")
                    else:
                        getattr(self.image, change)(STRAY, target)
                    self.failures(name + " is referenced outside the probes: stray")

    def test_probe_pointer_table_fails_but_unwind_entry_does_not(self):
        self.assertEqual(self.image.audit()[1], [])
        struct.pack_into("<I", self.image.data, 20, HEAD)
        self.failures("koko_h3_head_probe is referenced outside the probes: 0x3c000014")

    def test_call_hidden_from_disassembly_is_found_in_bytes(self):
        pc = STRAY + 0x41
        self.image.code[pc - 0x42000000:pc - 0x42000000 + 3] = call8(pc, PROBE)
        self.failures("koko_h3_peripheral_probe is referenced outside the probes: " + hex(pc))

    def test_call_bytes_inside_an_instruction_only_pass_in_clean_code(self):
        pc = STRAY + 5
        self.image.add(STRAY, "mov.n\ta2, a3")
        self.image.code[pc - 0x42000000:pc - 0x42000000 + 3] = call8(pc, PROBE)
        lines, failures = self.image.audit()
        self.assertEqual(failures, [])
        self.assertIn("coincidental bytes inside decoded instructions: " + hex(pc), "\n".join(lines))
        self.image.add(STRAY, ".byte\t0xff")
        self.failures("koko_h3_peripheral_probe is referenced outside the probes: " + hex(pc))

    def test_startup_entry_in_project_code_fails(self):
        for offset, label in ((0, "constructor"), (8, "init record")):
            with self.subTest(label):
                self.image = Image()
                struct.pack_into("<I", self.image.data, offset, START)
                self.failures("Startup entry camera_start reaches")

    def test_startup_entry_reaching_peripheral_fails(self):
        self.image.literal(CTOR, STRAY)
        self.image.call(STRAY, I2C)
        self.failures("Startup entry sdk_ctor reaches i2c_new_master_bus <- stray <- sdk_ctor")

    def test_coincidental_literal_in_undecoded_data_is_not_an_edge(self):
        self.image.add(CTOR, ".byte\t0xd0")
        self.image.literal(CTOR, I2C)
        lines, failures = self.image.audit()
        self.assertEqual(failures, [])
        self.assertIn("l32r edges not followed: sdk_ctor", "\n".join(lines))
        self.image.call(CTOR, I2C)
        self.failures("Startup entry sdk_ctor reaches i2c_new_master_bus <- sdk_ctor")

    def test_undecoded_startup_entry_fails(self):
        struct.pack_into("<I", self.image.data, 0, 0x42005500)
        self.failures("Startup entry 0x42005500 was not decoded")

    def test_arduino_startup_reaching_peripheral_fails(self):
        self.image.call(MAIN, I2C)
        self.failures("Arduino startup reaches i2c_new_master_bus")

    def test_blind_parser_fails_controls(self):
        self.image.bodies = {address: ["entry\ta1, 32", "retw.n"] for address in self.image.bodies}
        for control in ("loopTask calls setup", "app_main loads loopTask literal", "callx decoded",
                        "probe reaches esp_camera_init"):
            self.failures("Parser control failed: " + control)

    def test_missing_map_attribution_or_symbols_fail(self):
        self.image.project = []
        self.failures("probe attributed to project object")
        del self.image.symbols["app_main"]
        self.image.bodies.pop(MAIN)
        with self.assertRaisesRegex(RuntimeError, "app_main"):
            self.image.audit()


class ParserTests(unittest.TestCase):
    def test_real_objdump_lines(self):
        code = build.Disassembly("""
4200a314 <_Z8loopTaskPv>:
4200a314:	004136        	entry	a1, 32
4200a32e:	274465        	call8	42031774 <_Z5setupv>
4200a33a:	d87881        	l32r	a8, 4200051c <_stext+0x4fc> (3fc9901c <loopTaskWDTEnabled>)
4200a350:	0008e0        	callx8	a8
4200a353:	fff8c6        	j	4200a33a <_Z8loopTaskPv+0x26>
4200a356:	400011        	l32r	a1, 40344434 <rom_rx_gain_force+0x33e008>
	...
""")
        self.assertEqual(code.counts, {"call": 1, "callx": 1, "l32r": 1, "l32r_unresolved": 1})
        self.assertEqual(code.callers(0x42031774), [(0x4200a314, 0x4200a32e, "call8")])
        self.assertEqual(code.callers(0x3fc9901c), [(0x4200a314, 0x4200a33a, "l32r")])

    def test_real_call_encodings(self):
        # Bytes copied from the reviewed ELF: one forward and one backward call8.
        for pc, encoded, target in ((0x4200a32e, 0x274465, 0x42031774), (0x42003494, 0xffc6e5, 0x42003104)):
            calls, _ = build.raw_references([(".text", pc, encoded.to_bytes(3, "little"), True)], {target})
            self.assertEqual(calls, {target: {pc}})

    def test_elf_sections(self):
        names = b"\0.text\0.bss\0.debug\0.names\0"
        elf = bytearray(52)
        elf[:6] = b"\x7fELF\x01\x01"
        rows = [(0,) * 6, (1, 1, 6, 0x42000000, 52, 4), (7, 8, 3, 0x3fc00000, 0, 64), (12, 1, 0, 0, 52, 4),
                (19, 3, 0, 0, 56, len(names))]
        struct.pack_into("<H", elf, 18, 94)
        struct.pack_into("<I", elf, 32, 56 + len(names))
        struct.pack_into("<HHH", elf, 46, 40, len(rows), 4)
        elf += b"code" + names + b"".join(struct.pack("<10I", *row, 0, 0, 0, 0) for row in rows)
        self.assertEqual(build.loaded_sections(bytes(elf)), [(".text", 0x42000000, b"code", True)])
        elf[18] = 3
        with self.assertRaisesRegex(RuntimeError, "Xtensa"):
            build.loaded_sections(bytes(elf))


class SymbolAndArtifactTests(unittest.TestCase):
    def symbols(self, names):
        return "".join(f"42000000 T {name}\n" for name in names)

    def test_required_and_unwrapped_symbols(self):
        names = build.REQUIRED + build.WRAPPED
        build.audit_symbols(self.symbols(names))
        for missing in ("koko_h3_head_probe", "__wrap_nvs_open"):
            with self.assertRaisesRegex(RuntimeError, "Missing linked symbols: " + missing):
                build.audit_symbols(self.symbols(name for name in names if name != missing))
        with self.assertRaisesRegex(RuntimeError, "Unwrapped write API.*esp_flash_write"):
            build.audit_symbols(self.symbols(names + ("esp_flash_write",)))

    def test_size_and_partition_limits(self):
        good = build.base.PARTITION_HASH
        self.assertEqual(build.audit_artifacts(build.OTA_LIMIT, good), [])
        self.assertEqual(build.OTA_LIMIT, 5177344)
        for size, digest in ((build.OTA_LIMIT + 1, good), (0, good), (1, "0" * 64)):
            self.assertEqual(len(build.audit_artifacts(size, digest)), 1)


class PathTests(unittest.TestCase):
    def test_spaces_above_common_parent_are_removed(self):
        arduino = PureWindowsPath(r"D:\My projects\ArduinoCLI")
        scratch = PureWindowsPath(r"d:\my projects\KoKo\KoKo-Temp")
        self.assertEqual(build.mapped_paths(PureWindowsPath("K:\\"), arduino, scratch),
                         (PureWindowsPath(r"K:\ArduinoCLI"), PureWindowsPath(r"K:\KoKo\KoKo-Temp")))

    def test_spaces_below_common_parent_are_rejected(self):
        with self.assertRaisesRegex(RuntimeError, "space-free"):
            build.mapped_paths(PureWindowsPath("K:\\"), PureWindowsPath(r"D:\a b\Arduino"),
                               PureWindowsPath(r"D:\a b\my temp"))

    def test_other_drives_are_rejected(self):
        good = PureWindowsPath(r"D:\tools")
        for other in (r"C:\Temp", r"\\server\share\temp"):
            for pair in ((good, PureWindowsPath(other)), (PureWindowsPath(other), good)):
                with self.assertRaisesRegex(RuntimeError, "resolve to D:"):
                    build.common_parent(*pair)

    def test_stage_is_exclusive_and_removed_on_failure(self):
        with tempfile.TemporaryDirectory() as temporary:
            scratch = Path(temporary)
            with self.assertRaisesRegex(ValueError, "compile"):
                with build.fixed_stage(scratch) as stage:
                    (stage / "file").write_text("x", encoding="utf-8")
                    with self.assertRaisesRegex(RuntimeError, "Another or interrupted"):
                        with build.fixed_stage(scratch):
                            pass
                    self.assertTrue(stage.is_dir())
                    raise ValueError("compile")
            self.assertEqual(list(scratch.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
