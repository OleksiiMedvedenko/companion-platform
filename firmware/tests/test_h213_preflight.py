"""Synthetic-only tests for expanded H213 recovery and exact read-only path."""
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0,str(TOOLS))
from H29ImagePlan import ImagePlan, OtaState, ota_record, APP_START, META_START, META_END, FLASH

spec = importlib.util.spec_from_file_location("preflight", TOOLS/"Prepare-H213-ReadOnly.py")
P = importlib.util.module_from_spec(spec)
spec.loader.exec_module(P)

class Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        old = bytearray(b"\xff"*FLASH)
        old[0xd000:META_END] = ota_record(1,OtaState.VALID)+ota_record(2,OtaState.VALID)
        # Non-erased bytes in the newly added sector must be preserved in recovery.
        old[0x62e000:0x62f000] = b"\x7b"*4096
        cls.previous=bytes(old)
        cls.app=b"\xe9"+b"n"*(P.APP_SIZE-1)
        cls.plan=ImagePlan(cls.previous,cls.app)

    def test_expanded_scope_and_recovery(self):
        self.assertEqual(self.plan.app_end,P.APP_END)
        for state in OtaState:
            candidate=self.plan.image(state)
            self.assertEqual(candidate[:META_START],self.previous[:META_START])
            self.assertEqual(candidate[META_END:APP_START],self.previous[META_END:APP_START])
            self.assertEqual(candidate[P.APP_END:],self.previous[P.APP_END:])
            app,meta,restored=self.plan.restore(candidate)
            self.assertEqual(app[-4096:],b"\x7b"*4096)
            self.assertEqual(meta,self.previous[META_START:META_END])
            self.assertEqual(restored,self.previous)
        changed=bytearray(self.plan.image(OtaState.PENDING));changed[P.APP_END]^=1
        with self.assertRaises(ValueError):self.plan.restore(bytes(changed))

    def test_receipt_requires_exact_live_and_copy(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp);report=folder/"report.txt"
            (folder/"h212-live-full.bin").write_bytes(self.previous)
            with self.assertRaises(ValueError):P.evidence(self.plan,self.plan.image(OtaState.NEW),folder,report)
            result=P.evidence(self.plan,self.previous,folder,report)
            self.assertEqual(result["appRange"],[APP_START,P.APP_END])
            self.assertEqual(result["h213PendingFullSha256"],P.sha(self.plan.image(OtaState.PENDING)))
            self.assertEqual((folder/"h212-expanded-ota1-extent.bin").read_bytes(),self.previous[APP_START:P.APP_END])
            self.assertEqual(json.loads(report.read_text()),result)
            with self.assertRaises(ValueError):P.evidence(self.plan,self.previous,folder,report)

    def test_readonly_command_guard(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(P.subprocess,"check_output",return_value="esptool v5.7.0") as call:
            dev=P.ReadOnlyDevice("COM3",Path(tmp))
            for bad in (("write-flash","0xe000","path"),("erase-flash",),("flash-id","--after","hard-reset"),("read-flash","0x0","0x1000","x")):
                with self.assertRaises(ValueError):dev.command(*bad)
            self.assertEqual(call.call_count,1)
            dev.command("flash-id")
            self.assertIn("no-reset",call.call_args.args[0])
            self.assertNotIn("hard-reset",call.call_args.args[0])

    def test_identity_fail_closed(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(P.subprocess,"check_output",return_value="esptool v5.7.0"):
            dev=P.ReadOnlyDevice("COM3",Path(tmp))
            with patch.object(dev,"command",return_value="wrong identity") as call:
                with self.assertRaises(ValueError):dev.capture()
                self.assertEqual(call.call_count,1)
            with patch.object(dev,"command",side_effect=[f"MAC: {P.MAC}\nSecure Boot: Disabled\nFlash Encryption: Disabled","Detected flash size: 8MB"]) as call:
                with self.assertRaises(ValueError):dev.capture()
                self.assertEqual(call.call_count,2)

    def test_exact_pins_required(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp);path=folder/P.OLD_PATH;path.parent.mkdir(parents=True)
            path.write_bytes(self.previous)
            app=bytearray(self.app);app[176:208]=bytes.fromhex(P.ELF_HASH);app[256:320]=P.REVISION.encode()
            app[-32:]=bytes.fromhex(P.sha(app[:-32]));app=bytes(app)
            report=("H2.13 EFFECTS CANDIDATE - NOT APPROVED\nELF SHA256="+P.ELF_HASH+
                    "\napp SHA256: "+P.sha(app)+"\npartitions SHA256: "+P.PARTITIONS+"\n").encode()
            (folder/"H213-effects-app.bin").write_bytes(app)
            (folder/"H213-effects-review.txt").write_bytes(report)
            with patch.multiple(P,OLD_FULL=P.sha(self.previous),OLD_APP=P.sha(self.previous[APP_START:APP_START+P.OLD_APP_SIZE]),
                                APP_HASH=P.sha(app),REPORT_HASH=P.sha(report)):
                self.assertEqual(P.load_plan(folder,folder).app_end,P.APP_END)
                (folder/"H213-effects-app.bin").write_bytes(app[:-1]+bytes([app[-1]^1]))
                with self.assertRaises(ValueError):P.load_plan(folder,folder)
                (folder/"H213-effects-app.bin").write_bytes(app)
                path.write_bytes(self.previous[:-1])
                with self.assertRaises(ValueError):P.load_plan(folder,folder)

if __name__=="__main__":
    print("SYNTHETIC READ-ONLY TESTS — no USB or flash writes")
    unittest.main()
