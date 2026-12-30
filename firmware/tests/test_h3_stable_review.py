"""Test the H3 stage 2 image audit with synthetic toolchain text. No SDK, Windows or hardware."""

import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest

FIRMWARE = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("h3_stable", FIRMWARE / "tools/Build-KoKoH3-Stable.py")
build = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(build)

BASE, TABLE = 0x42000000, 0x3c000000
RUN = "_ZN4koko2h312_GLOBAL__N_1L3runEPv"
READ, ATTACH = build.DEVICE_READ, build.DEVICE_ATTACH + "P16i2c_master_bus_t"
SERVO_IO = build.H3 + "12_GLOBAL__N_19BoardHead4lineEb"
WORKER = "_ZN12_GLOBAL__N_1L6workerEPv"
BEFORE, AFTER = build.RAIL_BEFORE + "Ev", build.RAIL_AFTER + "Ev"
M5_INIT, M5_WRITE = "_ZN4lgfx2v13i2c4initEi", "_ZN4lgfx2v13i2c14writeRegister8EihhhJ"
PROJECT = (build.SLOT_REVIEW, build.SETUP, build.LOOP, RUN, build.HEAD_STEP, build.HEAD_SETUP, build.HEAD_WRITE, build.MOTOR_WRITE, build.HEAD_CUT, build.SERVO_START, SERVO_IO, build.DEVICE_WRITE,
           BEFORE, AFTER, READ, ATTACH, "koko_tls_date_review", WORKER, "koko_radio_start", "koko_radio_stop", "__wrap_koko_radio_stop", *build.WRAPPED)
SDK = (build.TASK, *build.SERVO_UART, "sdk_ctor", "sdk_init", M5_INIT, M5_WRITE, "m5_light", "SCCB_Write", "SCCB_Deinit", "stray", "initArduino",
       "i2c_new_master_bus", "i2c_del_master_bus", "i2c_master_transmit", "i2c_master_receive", "i2c_master_transmit_receive",
       "i2c_master_multi_buffer_transmit", "i2c_master_probe", "i2c_master_bus_add_device", "SCCB_Read", "SCCB_Probe",
       "SCCB_Install_Device", *build.CAMERA,
       "__wrap_SCCB_Probe", "__wrap_SCCB_Init", *(name for name in build.SECURITY if name != "koko_tls_date_review"))
CALLS = ((build.SETUP, build.SLOT_REVIEW), (WORKER, "__wrap_koko_radio_stop"), ("__wrap_koko_radio_stop", "koko_radio_stop"), ("koko_radio_start", "koko_radio_stop"),
         (build.TASK, build.SETUP), (build.TASK, build.LOOP), (build.SETUP, BEFORE), (build.SETUP, AFTER),
         (build.LOOP, build.HEAD_STEP), (build.HEAD_STEP, build.HEAD_SETUP), (build.HEAD_WRITE, build.DEVICE_WRITE), (build.MOTOR_WRITE, build.DEVICE_WRITE), (build.LOOP, build.SERVO_START), (build.SETUP, build.HEAD_CUT),
         *((SERVO_IO, name) for name in build.SERVO_UART),
         (build.DEVICE_WRITE, "i2c_master_transmit"), ("SCCB_Write", "i2c_master_transmit"),
         ("i2c_master_transmit", "i2c_master_multi_buffer_transmit"), (READ, "i2c_master_transmit_receive"),
         ("SCCB_Read", "i2c_master_receive"), ("SCCB_Probe", "i2c_master_probe"), (ATTACH, "i2c_master_bus_add_device"),
         ("SCCB_Install_Device", "i2c_master_bus_add_device"),
         (BEFORE, "i2c_new_master_bus"), (M5_INIT, "i2c_new_master_bus"), (BEFORE, "i2c_del_master_bus"),
         ("SCCB_Deinit", "i2c_del_master_bus"), (RUN, "esp_camera_init"), ("m5_light", M5_WRITE),
         ("koko_tls_date_review", "mbedtls_ssl_conf_authmode"), ("koko_tls_date_review", "mbedtls_ssl_conf_verify"))


class Image:
    """A minimal passing image; tests change one property at a time."""

    def __init__(self):
        self.symbols = {name: BASE + 0x1000 + 0x100 * index for index, name in enumerate(PROJECT + SDK)}
        self.bodies = {name: ["entry\ta1, 32", "callx8\ta8", "retw.n"] for name in self.symbols}
        self.symbols.update({"__preinit_array_start": TABLE, "__init_array_end": TABLE + 4,
                             "_esp_sys_init_fn_start": TABLE + 8, "_esp_sys_init_fn_end": TABLE + 16})
        self.data = bytearray(struct.pack("<9I", self.symbols["sdk_ctor"], 0, self.symbols["sdk_init"], 1,
                                          self.symbols[build.HEAD_WRITE], 0, 0, 0, self.symbols[build.MOTOR_WRITE]))  # one vtable slot each
        self.extra, self.code = "", bytearray(0x8000)
        for owner, target in CALLS:
            self.call(owner, target)

    def call(self, owner, target, op="call8"):
        text = f"{self.symbols[target]:x} <{target}>"
        self.bodies[owner].insert(-1, f"l32r\ta8, 42000020 <_stext> ({text})" if op == "l32r" else f"{op}\t{text}")

    def audit(self, camera=True, ends=None, cref=""):
        text = "Disassembly of section .flash.text:\n"
        for name, body in self.bodies.items():
            start = self.symbols[name]
            text += f"\n{start:08x} <{name}>:\n"
            text += "".join(f"{start + 3 * index:x}:\t004136        \t{op}\n" for index, op in enumerate(body))
        mapping = "".join(f" .text.f\n                0x{self.symbols[name]:x}       0x100 K:\\T\\build\\sketch\\src\\a.cpp.o\n"
                          for name in PROJECT) + cref
        sections = [(".flash.text", BASE, bytes(self.code), True), (".flash.rodata", TABLE, bytes(self.data), False)]
        lines, failures = build.audit_calls(text + self.extra, self.symbols, sections, mapping, camera, ends)
        return lines, build.audit_names(self.symbols, camera) + failures


class StableAuditTests(unittest.TestCase):
    def setUp(self):
        self.image = Image()

    def failures(self, expected):
        failures = self.image.audit()[1]
        self.assertTrue(any(expected in item for item in failures), failures)

    def add(self, name):
        self.image.symbols[name] = BASE + 0x7000

    def test_good_image_passes_and_lists_callers(self):
        lines, failures = self.image.audit()
        self.assertEqual(failures, [])
        report = "\n".join(lines)
        self.assertIn("esp_camera_init: " + RUN, report)
        self.assertRegex(report, r"i2c_new_master_bus: \S*readRailBeforeDisplay\S* @\w+ call8; _ZN4lgfx2v13i2c4initEi")
        self.assertIn("M5GFX I2C writers called from: m5_light", report)

    def test_new_callers_of_reviewed_functions_fail(self):
        for owner, target in ((build.SETUP, "esp_camera_init"), (build.LOOP, "esp_camera_init"),
                              ("stray", "i2c_new_master_bus"), ("stray", "i2c_del_master_bus"), ("stray", "i2c_master_transmit"),
                              ("stray", "i2c_master_receive"), ("stray", "i2c_master_transmit_receive"),
                              ("stray", "i2c_master_multi_buffer_transmit"), ("stray", "i2c_master_probe"),
                              (build.LOOP, "i2c_master_bus_add_device"),
                              (build.SETUP, build.HEAD_SETUP), (build.SETUP, build.HEAD_STEP), (BEFORE, build.DEVICE_WRITE),
                              (build.SETUP, build.HEAD_WRITE), (build.LOOP, BEFORE), (build.SETUP, build.MOTOR_WRITE), (BEFORE, build.SERVO_START), (build.LOOP, build.HEAD_CUT),
                              (build.LOOP, "uart_write_bytes"), ("stray", "uart_driver_install"),
                              ("stray", "mbedtls_ssl_conf_authmode"), (WORKER, "koko_radio_stop"),
                              (build.LOOP, "__wrap_koko_radio_stop")):
            for op in ("call8", "l32r", "j"):
                with self.subTest(owner=owner, target=target, op=op):
                    self.image = Image()
                    self.image.call(owner, target, op)
                    self.failures(f"{target} has an unreviewed caller: {owner}")

    def test_missing_known_edge_fails(self):
        for owner, target in ((RUN, "esp_camera_init"), (build.LOOP, build.HEAD_STEP), (build.TASK, build.LOOP)):
            with self.subTest(target=target):
                self.image = Image()
                self.image.bodies[owner] = [op for op in self.image.bodies[owner] if target not in op]
                self.failures("Parser control failed")

    def test_undecoded_words_fail(self):
        self.image.extra = "42007000:\t81004136 \t\n"
        self.failures("1 words were not disassembled")

    def test_call_bytes_count_only_where_the_decoding_is_unsure(self):
        # Byte 1 of the second instruction looks like a call. Data follows the function.
        def failures(body, size=0x100):
            self.image = image = Image()
            image.bodies["stray"] = body
            pc, target = image.symbols["stray"] + 4, image.symbols["i2c_master_receive"]
            word = ((target - (pc & ~3) - 4) // 4 & 0x3ffff) << 6 | 0x25
            image.code[pc - BASE:pc - BASE + 3] = word.to_bytes(3, "little")
            return [item for item in image.audit(ends={pc - 4: pc - 4 + size})[1] if "unattributed" in item]
        self.assertEqual(failures(["entry\ta1, 32", "or\ta1, a1, a1", "retw.n", ".byte\t0x60"]), [])
        self.assertEqual(len(failures(["entry\ta1, 32", ".byte\t0x60", "retw.n"])), 1)
        self.assertEqual(failures([".byte\t0x60", "or\ta1, a1, a1", "retw.n"], 3), [])
        self.assertEqual(len(failures([".byte\t0x60", "or\ta1, a1, a1", "retw.n"])), 1)

    def test_call_bytes_in_a_prebuilt_object_count_when_it_names_the_function(self):
        library, user = "K:/lib\\libc.a(a.o)", "K:/lib\\driver.a(b.o)"
        def failures(users, name="i2c_master_receive", project=False):
            self.image = image = Image()
            owner = build.SETUP if project else "stray"
            image.bodies[owner] = ["entry\ta1, 32", ".byte\t0x60", "retw.n"]
            pc, target = image.symbols[owner] + 4, image.symbols[name]
            image.code[pc - BASE:pc - BASE + 3] = (((target - (pc & ~3) - 4) // 4 & 0x3ffff) << 6 | 0x25).to_bytes(3, "little")
            place = "" if project else f" .text.s\n                0x{image.symbols[owner]:x}       0x100 {library}\n"
            table = "\nCross Reference Table\n\nSymbol    File\n" + (f"{name}    {user}\n" + "".join(f"          {one}\n" for one in users) if users is not None else "")
            return [item for item in image.audit(cref=place + table)[1] if "unattributed" in item]
        self.assertEqual(failures([]), [])
        self.assertEqual(len(failures([library])), 1)
        self.assertEqual(len(failures(None)), 1)  # not in the table: nothing is known
        self.assertEqual(len(failures([], project=True)), 1)
        self.assertEqual(len(failures([], name="koko_radio_stop")), 1)

    def test_only_literal_loads_and_call0_after_the_function_end_are_ignored(self):
        self.assertEqual(build.symbol_ends("42001000 0000001f T f\n42001000 00000003 W g\n42002000 T asm\n"), {0x42001000: 0x4200101f})
        for op, size, count in (("l32r", 3, 0), ("l32r", 0x100, 1), ("call0", 3, 0), ("call0", 0x100, 1), ("call8", 3, 1)):
            with self.subTest(op=op, size=size):
                self.image = Image()
                self.image.call("stray", "i2c_del_master_bus", op)
                start = self.image.symbols["stray"]
                if op == "call0":  # the same bytes in the image
                    index = next(i for i, line in enumerate(self.image.bodies["stray"]) if line.startswith("call0"))
                    pc = start + 3 * index
                    word = ((self.image.symbols["i2c_del_master_bus"] - (pc & ~3) - 4) // 4 & 0x3ffff) << 6 | 5
                    self.image.code[pc - BASE:pc - BASE + 3] = word.to_bytes(3, "little")
                failures = self.image.audit(ends={start: start + size})[1]
                self.assertEqual(sum("i2c_del_master_bus has an unreviewed caller: stray" in item for item in failures), count)
                self.assertFalse([item for item in failures if "unattributed" in item])

    def test_second_pointer_to_the_head_write_fails(self):
        struct.pack_into("<I", self.image.data, 24, self.image.symbols[build.HEAD_WRITE])
        self.failures("is referenced by pointer")

    def test_project_code_must_not_write_through_m5gfx(self):
        self.image.call(build.LOOP, M5_WRITE)
        self.failures("Project code writes I2C through M5GFX: " + build.LOOP)

    def test_startup_code_must_not_reach_reviewed_functions(self):
        self.image.call("sdk_ctor", RUN)
        self.failures("Startup entry sdk_ctor reaches esp_camera_init")

    def test_library_leftovers_need_their_known_caller(self):
        for name, owner in (("rgbLedWrite", build.LOOP), ("esp_ota_mark_app_valid_cancel_rollback", build.SETUP)):
            with self.subTest(name=name):
                self.image = Image()
                self.add(name)
                self.assertEqual(self.image.audit()[1], [])
                self.image.call(owner, name)
                self.failures(f"{name} has an unreviewed caller: {owner}")

    def test_forbidden_and_missing_symbols_fail(self):
        for name in ("_ZN8SCServo8WritePosEhtt", "_ZN2m59M5Unified5beginEv", "i2s_new_channel", "i2s_channel_write", "led_strip_new_rmt_device",
                     "bsp_i2c_init", "_ZN8SMS_STS10WritePosExEhshh", "esp_ota_set_boot_partition"):
            with self.subTest(name=name):
                self.image = Image()
                self.add(name)
                self.failures("Forbidden hardware code linked: " + name)
        self.image = Image()
        self.add("nvs_open")
        self.failures("Unwrapped write API in linked image: nvs_open")
        for name in ("__wrap_nvs_open", "__wrap_SCCB_Probe", "mbedtls_ssl_set_hostname", build.HEAD_SETUP):
            with self.subTest(missing=name):
                symbols = dict(Image().symbols)
                del symbols[name]
                self.assertIn("Missing linked symbols: " + name, build.audit_names(symbols, True))
        for name in ("SCCB_Init", build.OLD_SLOT_REVIEW):
            self.image = Image()
            self.add(name)
            self.failures("Symbols that must not be linked: " + name)

    def test_image_without_camera(self):
        self.image.bodies[RUN] = self.image.bodies[RUN][:1] + ["retw.n"]
        self.assertTrue(any("esp_camera_init" in item for item in self.image.audit(camera=False)[1]))
        for name in (*build.CAMERA, "SCCB_Write", "SCCB_Deinit", "SCCB_Read", "SCCB_Probe", "SCCB_Install_Device",
                     "i2c_master_receive", "i2c_master_probe"):
            del self.image.symbols[name], self.image.bodies[name]
        self.assertEqual(self.image.audit(camera=False)[1], [])

    def test_size_partition_and_reproducibility(self):
        good = build.base.PARTITION_HASH
        self.assertEqual(build.audit_builds("a", "a", build.link.OTA_LIMIT, good), [])
        self.assertEqual(len(build.audit_builds("a", "b", build.link.OTA_LIMIT + 1, "x")), 3)

    def test_i2c_addresses_are_fixed(self):
        changes = (("RailProbe.hpp", "rail_aw9523_address = 0x58", "rail_aw9523_address = 0x59"),
                   ("InternalBus.hpp", "device_{head_sensor_address}", "device_{rail_py32_address}"),
                   ("InternalBus.hpp", "device_{head_sensor_address};", "device_{head_sensor_address}; InternalDevice more_{0x40};"),
                   ("CameraTask.cpp", "gc0308Address = 0x21", "gc0308Address = 0x68"),
                   ("MediaTask.cpp", "namespace koko::h3 {", "void f() { servo_torque(servo, true); }\nnamespace koko::h3 {"),
                   ("CameraTask.cpp", "namespace koko::h3 {", "void f() { servo_goal(servo, 460, 20, frame); }\nnamespace koko::h3 {"),
                   ("MediaTask.cpp", "namespace koko::h3 {", "void f() { i2c_master_bus_add_device(a, b, c); }\nnamespace koko::h3 {"))
        with tempfile.TemporaryDirectory() as folder:
            sketch = Path(folder) / build.NAME
            build.stage_sources(FIRMWARE, sketch, True)
            self.assertEqual(build.audit_addresses(sketch / "src"), [])
            for name, old, new in changes:
                with self.subTest(change=new):
                    path = next(item for item in (sketch / "src").rglob(name))
                    text = path.read_text(encoding="utf-8")
                    self.assertIn(old, text)
                    path.write_text(text.replace(old, new, 1), encoding="utf-8")
                    self.assertTrue(build.audit_addresses(sketch / "src"))
                    path.write_text(text, encoding="utf-8")

    def test_static_memory(self):
        text = "  8 .dram0.data   0000cd0c  3fc95200  3fc95200  0003d200  2**4\n 11 .flash.text   000e9ef8  42000020  42000020  0 2\n"
        self.assertEqual(build.static_memory(text), {".dram0.data": 0xcd0c})

    def test_staged_layout_and_profile(self):
        for camera in (True, False):
            with self.subTest(camera=camera), tempfile.TemporaryDirectory() as folder:
                sketch = Path(folder) / build.NAME
                build.stage_sources(FIRMWARE, sketch, camera)
                names = {path.relative_to(sketch / "src").as_posix() for path in (sketch / "src").rglob("*") if path.is_file()}
                self.assertLessEqual({"StableMain.cpp", "CameraTask.cpp", "MediaTask.cpp", "InternalBus.cpp", "SlotReview.cpp", "RadioFlashGuard.cpp",
                                      "StableLifecycle.hpp", "h3-stable/CapabilityPump.hpp", "h3-review/K151Pins.hpp"}, names)
                self.assertFalse({"ReviewMain.cpp", "LinkBindings.cpp", "InterfaceProbe.cpp", "M5PeripheralProbe.cpp"} &
                                 {name.split("/")[-1] for name in names})
                profile = (sketch / "src/device/DeviceProfile.hpp").read_text(encoding="utf-8")
                self.assertIn('KOKO_FIRMWARE_LABEL "H3"', profile)
                self.assertIn(f"KOKO_H3_CAMERA {int(camera)}\n", profile)


if __name__ == "__main__":
    unittest.main()
