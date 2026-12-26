"""Synthetic-only tests of the H3 to H2.13 return plan and its fake-device flow."""
import contextlib
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
from H29ImagePlan import APP_START, FLASH, META_END, META_START, OtaState, SLOT_END, ota_record
from H3ReturnPlan import EXTENT, OPTIONAL, REGIONS, STOP, ReturnPlan, Write, boots, image_ok

spec = importlib.util.spec_from_file_location("h3_return", TOOLS / "Restore-H213-From-H3.py")
R = importlib.util.module_from_spec(spec)
spec.loader.exec_module(R)

SCRATCH = TOOLS.parents[2] / "KoKo-Temp"  # keeps large test files on D: locally
MAC = "02:00:00:00:00:01"
ABORTED = ota_record(2, OtaState.NEW)[:24] + struct.pack("<I", 4) + ota_record(2, OtaState.NEW)[28:]


def app(fill, size):
    body = bytes([fill]) * size
    data = bytes([0xE9, 1]) + bytes(21) + b"\x01" + struct.pack("<II", 0x3C000000, size) + body
    end = (len(data) // 16 + 1) * 16
    data = data.ljust(end - 1, b"\0") + bytes([0xEF ^ (fill if size % 2 else 0)])
    return data + hashlib.sha256(data).digest()


def patched(image, *changes):
    result = bytearray(image)
    for start, data in changes:
        result[start:start + len(data)] = data
    return bytes(result)


OLD_APP, H3_APP, BIG_APP = app(0x21, 0x11001), app(0x33, 0x9003), app(0x44, 0x200001)
REFERENCE = patched(b"\xff" * FLASH, (0, b"\xe9boot"), (0x9000, b"nvs"), (0x20000, b"\xe9factory"),
                    (0xD000, ota_record(1, OtaState.VALID) + ota_record(2, OtaState.VALID)),
                    (APP_START, OLD_APP), (SLOT_END, b"assets"))
PLANNER = ReturnPlan(REFERENCE)


def trial(new_app=H3_APP, meta=ota_record(2, OtaState.PENDING), *changes):
    slot = new_app.ljust((len(new_app) + 4095) // 4096 * 4096, b"\xff")
    return patched(REFERENCE, (APP_START, slot), (META_START, meta), *changes)


class PowerLoss(RuntimeError):
    pass


class FakeEsptool:
    """Interprets the real command lines on an in-memory flash."""

    def __init__(self, flash):
        self.flash = bytearray(flash)
        self.calls, self.writes, self.resets = [], [], 0
        self.version, self.mac = "esptool v5.7.0", MAC
        self.security = "Secure Boot: Disabled\nFlash Encryption: Disabled"
        self.geometry = "Flash type set in eFuse: quad (4 data lines)\nDetected flash size: 16MB"
        self.cut = self.short = self.corrupt = None

    def __call__(self, cmd, **options):
        assert cmd[:3] == [sys.executable, "-m", "esptool"]
        self.calls.append(cmd[3:])
        if cmd[3:] == ["version"]:
            return self.version
        assert cmd[3:7] == ["--chip", "esp32s3", "--port", "COM9"] and cmd[7] == "--after"
        args = cmd[9:]
        if cmd[8] == "hard-reset":
            assert args == ["flash-id"]
            self.resets += 1
        else:
            assert cmd[8] == "no-reset"
        if args[0] == "get-security-info":
            return f"MAC:   {self.mac}\n{self.security}\n"
        if args[0] == "flash-id":
            return self.geometry
        start, path = int(args[1], 16), Path(args[-1])
        if args[0] == "read-flash":
            data = bytes(self.flash[start:start + int(args[2], 16)])
            if self.corrupt and self.corrupt in path.name:
                data = data[:-1] + bytes([data[-1] ^ 1])
            path.write_bytes(data[:-1] if self.short and self.short in path.name else data)
            return ""
        assert args[0] == "write-flash"
        data = path.read_bytes()
        if self.cut and self.cut[0] in path.name:
            data = data[:self.cut[1]]
        self.flash[start:start + len(data)] = data
        self.writes.append(path.name)
        if self.cut and self.cut[0] in path.name:
            raise PowerLoss("power lost")
        return ""


def consent(prompt):
    return prompt.removeprefix("Type ").split(" to ")[0]


class Tests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=SCRATCH if SCRATCH.is_dir() else None)
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()

    def device(self, fake, name="run"):
        folder = self.root / name
        folder.mkdir()
        return R.Device("COM9", folder, MAC, fake)

    def execute(self, device, *args, **options):
        with contextlib.redirect_stdout(io.StringIO()):
            return R.execute(device, PLANNER, *args, **{"ask": consent, **options})

    def test_regions_cover_flash(self):
        self.assertEqual([r[1] for r in REGIONS] + [FLASH], [0] + [r[2] for r in REGIONS])

    def test_every_region_is_classified(self):
        self.assertEqual(PLANNER.plan(REFERENCE).kind, "nothing")
        for name, start, end, policy in REGIONS:
            for offset in (start, end - 1):
                live = patched(trial(), (offset, bytes([trial()[offset] ^ 1])))
                plan = PLANNER.plan(live)
                self.assertIn(name, plan.changed)
                self.assertEqual(plan.kind, {STOP: "stop", "choice": "choice"}.get(policy, "restorable"), name)
                self.assertEqual(bool(plan.writes), policy == "restore")

    def test_trial_states_and_larger_app(self):
        for meta in (*(ota_record(2, s) for s in OtaState), ABORTED, b"\xff" * 4096, b"\0" * 4096):
            for new_app in (H3_APP, BIG_APP):
                plan = PLANNER.plan(trial(new_app, meta))
                self.assertEqual(plan.kind, "restorable")
                self.assertEqual(plan.expected, REFERENCE)
                self.assertEqual(plan.writes[0].region, "ota1")
                self.assertEqual(len(plan.writes[0].data), SLOT_END - APP_START)
        last = PLANNER.plan(patched(REFERENCE, (SLOT_END - 1, b"\0")))
        self.assertEqual([w.region for w in last.writes], ["ota1"])

    def test_optional_regions_need_one_choice_each(self):
        live = trial(H3_APP, ABORTED, (0x9100, b"changed"), (0xB00000, b"changed"), (0xE00000, b"dump"))
        self.assertEqual(PLANNER.plan(live).undecided, OPTIONAL)
        self.assertEqual(PLANNER.plan(live, ["nvs"], ["assets"]).undecided, ("coredump",))
        plan = PLANNER.plan(live, ["coredump", "assets"], ["nvs"])
        self.assertEqual([w.region for w in plan.writes], ["ota1", "assets", "coredump", "otadata-second"])
        self.assertEqual(plan.expected, patched(REFERENCE, (0x9100, b"changed")))
        for restore, keep in ((["nvs"], ["nvs"]), (["nvs", "nvs"], []), (["ota0"], []), (["ota1"], [])):
            with self.assertRaises(ValueError):
                PLANNER.plan(live, restore, keep)
        with self.assertRaises(ValueError):
            PLANNER.plan(trial(), ["nvs"])
        self.assertEqual(PLANNER.plan(patched(REFERENCE, (0xE00000, b"dump")), keep=["coredump"]).kind, "nothing")

    def test_forbidden_change_beats_any_choice(self):
        live = trial(H3_APP, ABORTED, (0x9100, b"x"), (0x20005, b"x"))
        plan = PLANNER.plan(live, ["nvs"])
        self.assertEqual((plan.kind, plan.writes), ("stop", ()))

    def test_bad_reference_and_length(self):
        for bad in (REFERENCE[:-1], patched(REFERENCE, (META_START, ABORTED)), patched(REFERENCE, (APP_START + 99, b"x"))):
            with self.assertRaises(ValueError):
                ReturnPlan(bad)
        with self.assertRaises(ValueError):
            PLANNER.plan(REFERENCE[:-1])

    def test_power_loss_at_every_point(self):
        """Table: starting metadata -> what boots after a full app but before metadata."""
        for meta, after_app in ((ota_record(2, OtaState.NEW), "ota1"), (ota_record(2, OtaState.PENDING), "ota0"),
                                (ota_record(2, OtaState.VALID), "ota1"), (ABORTED, "ota0")):
            flash = trial(BIG_APP, meta, (0xE00000, b"dump"), (0x9100, b"x"))
            plan = PLANNER.plan(flash, ["nvs", "coredump"])
            for write in plan.writes:
                size = len(write.data)
                for cut in sorted({0, 1, 8, 24, 28, 31, 32, 4096, len(OLD_APP) - 1, len(OLD_APP), size}):
                    if cut > size:
                        continue
                    torn = patched(flash, (write.start, write.data[:cut]))
                    # Erased-ahead variant: the rest of the region is already blank.
                    blank = patched(torn, (write.start + cut, b"\xff" * (size - cut)))
                    for image in (torn, blank):
                        slot = image[APP_START:SLOT_END]
                        if boots(image) == "ota1" and not slot.startswith(OLD_APP):
                            self.assertTrue(slot.startswith(BIG_APP))  # H3 still intact
                        # A reset may only touch metadata, so a new run can always finish.
                        again = PLANNER.plan(image, [n for n in ("nvs", "coredump") if n in PLANNER.changed(image)])
                        self.assertIn(again.kind, ("restorable", "nothing"))
                        self.assertEqual(again.expected, REFERENCE)
                flash = patched(flash, (write.start, write.data))
                if write.region != "otadata-second":
                    self.assertEqual(boots(flash), after_app)
            self.assertEqual(flash, REFERENCE)
            self.assertEqual(boots(flash), "ota1")

    def test_image_check(self):
        self.assertTrue(image_ok(OLD_APP + b"\xff" * 64))
        for bad in (b"", OLD_APP[:-1], patched(OLD_APP, (100, b"x")), b"\xff" * 4096):
            self.assertFalse(image_ok(bad))

    def test_full_return(self):
        fake = FakeEsptool(trial(BIG_APP, ABORTED, (0xE00000, b"dump"), (0x9100, b"mine")))
        before = bytes(fake.flash)
        device = self.device(fake)
        self.assertEqual(self.execute(device, ["coredump"], ["nvs"]), "restored")
        self.assertEqual(bytes(fake.flash), patched(REFERENCE, (0x9100, b"mine")))
        self.assertEqual(fake.writes, ["write-ota1.bin", "write-coredump.bin", "write-otadata-second.bin"])
        self.assertEqual((device.folder / "before-full.bin").read_bytes(), before)
        self.assertEqual(fake.resets, 1)
        self.assertEqual(fake.calls[-1][-3:], ["--after", "hard-reset", "flash-id"])
        self.assertTrue((device.folder / "complete.json").exists())
        for path in device.folder.glob("*.json"):
            self.assertNotIn(MAC, path.read_text())

    def test_no_write_outcomes(self):
        for name, live, kind in (("same", REFERENCE, "nothing"), ("choice", trial(H3_APP, ABORTED, (0x9100, b"x")), "choice"),
                                 ("stop", trial(H3_APP, ABORTED, (0x20005, b"x")), "stop")):
            fake = FakeEsptool(live)
            self.assertEqual(self.execute(self.device(fake, name)), kind)
            self.assertEqual((fake.writes, fake.resets), ([], 0))

    def test_consent(self):
        for name, answers, calls in (("read", ["yes"], 1), ("write", [R.READ_PHRASE, "RESTORE H213"], 4)):
            fake = FakeEsptool(trial())
            with self.assertRaisesRegex(ValueError, "Not authorized"):
                self.execute(self.device(fake, name), ask=lambda _: answers.pop(0))
            self.assertEqual((len(fake.calls), fake.writes, fake.resets), (calls, [], 0))
        one, two = PLANNER.plan(trial()), PLANNER.plan(trial(H3_APP, ABORTED, (0xE00000, b"d")), keep=["coredump"])
        self.assertNotEqual(R.phrase(one), R.phrase(two))

    def test_wrong_device_or_configuration(self):
        for index, change in enumerate(({"mac": "02:00:00:00:00:02"}, {"security": "Secure Boot: Enabled\nFlash Encryption: Disabled"},
                                        {"security": "Secure Boot: Disabled\nFlash Encryption: Enabled"},
                                        {"geometry": "quad (4 data lines)\nDetected flash size: 8MB"},
                                        {"geometry": "octal (8 data lines)\nDetected flash size: 16MB"})):
            fake = FakeEsptool(trial())
            vars(fake).update(change)
            with self.assertRaises(ValueError):
                self.execute(self.device(fake, str(index)))
            self.assertFalse(any("read-flash" in call for call in fake.calls))
            self.assertEqual((fake.writes, fake.resets), ([], 0))
        fake = FakeEsptool(trial())
        for version in ("esptool v5.7.1", "esptool v15.7.0", "esptool v5.7.0-dev"):
            fake.version = version
            with self.assertRaises(ValueError):
                R.Device("COM9", self.root, MAC, fake)
        with self.assertRaises(ValueError):
            R.Device("/dev/ttyUSB0", self.root, MAC, fake)

    def test_failed_reads_never_reset(self):
        for index, (fault, name, writes) in enumerate((
                ("short", "before", 0), ("short", "readback-ota1", 1), ("corrupt", "readback-ota1", 1),
                ("corrupt", "readback-otadata", 2), ("short", "restored", 2), ("corrupt", "restored", 2))):
            fake = FakeEsptool(trial())
            setattr(fake, fault, name)
            device = self.device(fake, str(index))
            with self.assertRaises(ValueError):
                self.execute(device)
            self.assertEqual((len(fake.writes), fake.resets), (writes, 0))
            self.assertFalse((device.folder / "complete.json").exists())
            with self.assertRaises(ValueError):
                device.boot()

    def test_interrupted_run_then_reviewed_rerun(self):
        for index, cut in enumerate((("ota1", 0x5000), ("coredump", 7), ("otadata", 4))):
            fake = FakeEsptool(trial(BIG_APP, ABORTED, (0xE00000, b"dump-data")))
            root = self.root / str(index)
            root.mkdir()
            fake.cut = cut
            with self.assertRaises(PowerLoss):
                self.execute(self.device(fake, f"{index}/{R.PREFIX}a"), ["coredump"])
            self.assertEqual(fake.resets, 0)
            with self.assertRaises(ValueError):
                R.check_history(root, [])
            R.check_history(root, [R.PREFIX + "a"])
            fake.cut = None
            left = [n for n in ("coredump",) if n in PLANNER.changed(bytes(fake.flash))]
            self.assertEqual(self.execute(self.device(fake, f"{index}/{R.PREFIX}b"), left), "restored")
            self.assertEqual(bytes(fake.flash), REFERENCE)

    def test_argument_guard(self):
        fake = FakeEsptool(trial())
        device = self.device(fake)
        path = device.folder / "write-ota1.bin"
        path.write_bytes(REFERENCE[APP_START:SLOT_END])
        other = str(device.folder / "x.bin")
        for args in ((), ("erase-flash",), ("erase-region", "0xe000", "0x1000"), ("flash-id", "--after", "hard-reset"),
                     ("read-flash", "0x0", "0x1000", other), ("read-flash", "0", hex(FLASH), other),
                     ("read-flash", "0x0", hex(FLASH), str(self.root / "x.bin")),
                     ("read-flash", "0x0", hex(FLASH), str(path)), ("read-flash", "0x0", hex(FLASH), "x.bin"),
                     ("write-flash", hex(APP_START), str(path)), ("write-flash", "--erase-all", hex(APP_START), str(path))):
            with self.assertRaises(ValueError, msg=args):
                device.command(*args)
        for args in (("flash-id",), ("get-security-info",)):
            with self.assertRaises(ValueError):
                device.command(*args, reset=True)
        writes = PLANNER.plan(trial()).writes
        with self.assertRaises(ValueError):
            device.authorize(writes[::-1])
        with self.assertRaises(ValueError):
            device.authorize([Write("ota0", EXTENT["ota0"][0], b"x")])
        device.authorize(writes)
        with self.assertRaises(ValueError):
            device.command("write-flash", hex(META_START), str(path))
        path.write_bytes(b"x")
        with self.assertRaises(ValueError):
            device.command("write-flash", hex(APP_START), str(path))
        self.assertEqual(len(fake.calls), 1)

    def test_environment_cannot_change_esptool(self):
        seen = {}
        def runner(cmd, **options):
            seen.update(options)
            return "esptool v5.7.0"
        with patch.dict(R.os.environ, {"ESPTOOL_CFGFILE": "x", "ESPTOOL_BEFORE": "no-reset"}):
            R.Device("COM9", self.root, MAC, runner)
        self.assertFalse([k for k in seen["env"] if k.upper().startswith("ESPTOOL")])
        self.assertEqual(seen["cwd"], self.root)

    def test_reference_pins(self):
        manifest = {"mac": MAC, "flashBytes": FLASH, "h213ValidFullSha256": R.sha(REFERENCE),
                    "h213AppSha256": R.sha(OLD_APP), "secureBoot": "disabled", "flashEncryption": "disabled"}
        (self.root / "h213-valid-full.bin").write_bytes(REFERENCE)
        def load(**changes):
            (self.root / "manifest.json").write_text(json.dumps(manifest | changes))
            return R.load_reference(self.root)
        with self.assertRaises(ValueError):
            load()
        with patch.multiple(R, VALID_FULL=R.sha(REFERENCE), APP_HASH=R.sha(OLD_APP), APP_SIZE=len(OLD_APP)):
            self.assertEqual(load()[1], MAC)
            for change in ({"mac": None}, {"mac": "x"}, {"h213ValidFullSha256": "0"}, {"secureBoot": "enabled"}):
                with self.assertRaises(ValueError):
                    load(**change)
            (self.root / "h213-valid-full.bin").write_bytes(REFERENCE[:-1] + b"\0")
            with self.assertRaises(ValueError):
                load()

    def test_cli_is_offline_and_device_mode_locked(self):
        live = self.root / "live.bin"
        live.write_bytes(trial(H3_APP, ABORTED, (0x9100, b"x")))
        with patch.object(R, "load_reference", return_value=(PLANNER, MAC)), \
                patch.object(subprocess, "check_output", side_effect=AssertionError), \
                patch.object(R, "Device", side_effect=AssertionError), \
                contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(R.main([]), 0)
            self.assertEqual(R.main(["--plan", str(live)]), 2)
            self.assertEqual(R.main(["--plan", str(live), "--keep", "nvs"]), 0)
            with self.assertRaisesRegex(ValueError, "locked"):
                R.main(["--device", "--port", "COM9"])
            live.write_bytes(b"short")
            with self.assertRaises(ValueError):
                R.main(["--plan", str(live)])


if __name__ == "__main__":
    unittest.main()
