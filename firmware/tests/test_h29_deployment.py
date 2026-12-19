"""Synthetic H29 deployment/review tests. No USB, HTTP, esptool or flash."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

TOOLS=Path(__file__).resolve().parents[1]/"tools"
sys.path.insert(0,str(TOOLS))
SPEC=importlib.util.spec_from_file_location("h29_deploy",TOOLS/"Deploy-H29-Stable.py")
D=importlib.util.module_from_spec(SPEC);SPEC.loader.exec_module(D)


class MockDevice:
    def __init__(self,flash):self.flash=bytearray(flash);self.writes=[];self.booted=False
    def read(self,offset,length,name):return bytes(self.flash[offset:offset+length])
    def write(self,offset,data,name):self.writes.append((offset,len(data)));self.flash[offset:offset+len(data)]=data
    def boot(self):self.booted=True


def fixture():
    original=bytearray(b"\xff"*D.FLASH)
    original[0xd000:D.META_END]=D.ota_record(1,2)+D.ota_record(2,2)
    original[D.APP_START:D.APP_START+64]=b"H"*64
    return bytes(original),b"\xe9"+bytes(D.APP_SIZE-1)


class DeploymentTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.folder=Path(self.tmp.name)
        self.journal=self.folder/"h29-attempt.json";self.staged=self.folder/"h29-staged.json"
        self.marker=self.folder/"h29-accept-attempt.json"
        self.original,self.app=fixture();self.plan=D.ImagePlan(self.original,self.app)

    def ready(self):
        D.save_once(self.journal,D.IDENTITY);D.save_once(self.staged,D.IDENTITY)
        return MockDevice(self.plan.image(D.OtaState.PENDING))

    def test_exact_install_accept_restore(self):
        dev=MockDevice(self.original);D.install(dev,self.plan,self.journal,self.staged)
        self.assertEqual(dev.flash,self.plan.image(D.OtaState.NEW));self.assertTrue(dev.booted)
        self.assertEqual(dev.writes,[(D.APP_START,D.APP_END-D.APP_START),(D.META_START,4096)])
        dev.flash[D.META_START:D.META_END]=D.ota_record(2,1);dev.writes.clear();dev.booted=False
        D.accept(dev,self.plan,self.journal,self.staged,self.marker)
        self.assertEqual(dev.writes,[(D.META_START,4096)]);self.assertEqual(dev.flash,self.plan.image(D.OtaState.VALID));self.assertTrue(dev.booted)
        D.restore(dev,self.original,self.journal)
        self.assertEqual(dev.flash,self.original);self.assertFalse(self.journal.exists())

    def test_changed_before_install(self):
        dev=MockDevice(self.original);dev.flash[0x9000]^=1
        with self.assertRaises(ValueError):D.install(dev,self.plan,self.journal,self.staged)
        self.assertFalse(dev.writes or dev.booted or self.journal.exists())

    def test_accept_requires_exact_pending(self):
        dev=self.ready()
        for state in (0,2,4):
            dev.flash[D.META_START:D.META_END]=D.ota_record(2,state)
            with self.assertRaises(ValueError):D.accept(dev,self.plan,self.journal,self.staged,self.marker)
        self.assertFalse(dev.writes or dev.booted or self.marker.exists())

    def test_accept_rejects_protected_or_app_delta(self):
        dev=self.ready()
        for address in (0x9000,D.APP_START,D.APP_END):
            dev.flash[address]^=1
            with self.assertRaises(ValueError):D.accept(dev,self.plan,self.journal,self.staged,self.marker)
            dev.flash[address]^=1
        self.assertFalse(dev.writes or dev.booted or self.marker.exists())

    def test_no_second_accept(self):
        dev=self.ready();D.save_once(self.marker,D.IDENTITY)
        with self.assertRaises(ValueError):D.accept(dev,self.plan,self.journal,self.staged,self.marker)
        self.assertFalse(dev.writes or dev.booted)

    def test_bad_readback_no_boot(self):
        class Bad(MockDevice):
            def read(self,offset,length,name):
                b=super().read(offset,length,name)
                return b"\x00"+b[1:] if name=="valid.bin" else b
        self.ready();dev=Bad(self.plan.image(D.OtaState.PENDING))
        with self.assertRaises(ValueError):D.accept(dev,self.plan,self.journal,self.staged,self.marker)
        self.assertEqual(dev.writes,[(D.META_START,4096)]);self.assertFalse(dev.booted);self.assertTrue(self.marker.exists())

    def test_restore_protected_delta_no_write(self):
        dev=self.ready();dev.flash[D.APP_END]^=1
        with self.assertRaises(ValueError):D.restore(dev,self.original,self.journal)
        self.assertFalse(dev.writes or dev.booted)

    def test_retry_exact_image_and_duplicate_denial(self):
        dev=self.ready();marker=self.folder/"h29-retry-attempt.json"
        D.retry(dev,self.plan,self.journal,self.staged,marker)
        self.assertEqual(dev.writes,[(D.META_START,4096)])
        self.assertEqual(dev.flash,self.plan.image(D.OtaState.NEW));self.assertTrue(dev.booted)
        dev.flash[:]=self.plan.image(D.OtaState.PENDING);dev.writes.clear();dev.booted=False
        with self.assertRaises(ValueError):D.retry(dev,self.plan,self.journal,self.staged,marker)
        self.assertFalse(dev.writes or dev.booted)

    def test_retry_aborted_only_exact(self):
        dev=self.ready();marker=self.folder/"h29-retry-attempt.json"
        dev.flash[D.META_START:D.META_END]=D.ota_record(2,4)
        D.retry(dev,self.plan,self.journal,self.staged,marker)
        self.assertEqual(dev.writes,[(D.META_START,4096)])

    def test_retry_rejects_all_other_states_and_changed_bytes(self):
        dev=self.ready();marker=self.folder/"h29-retry-attempt.json"
        for state in (D.OtaState.NEW,D.OtaState.VALID):
            dev.flash[:]=self.plan.image(state)
            with self.assertRaises(ValueError):D.retry(dev,self.plan,self.journal,self.staged,marker)
        for address in (0x9000,0xd000,D.APP_START,D.APP_END):
            dev.flash[:]=self.plan.image(D.OtaState.PENDING);dev.flash[address]^=1
            with self.assertRaises(ValueError):D.retry(dev,self.plan,self.journal,self.staged,marker)
        self.assertFalse(dev.writes or dev.booted or marker.exists())

    def test_retry_rejects_existing_review_or_acceptance(self):
        dev=self.ready();marker=self.folder/"h29-retry-attempt.json"
        for name in ("h29-review.json","h29-accept-attempt.json"):
            record=self.folder/name;record.touch()
            with self.assertRaises(ValueError):D.retry(dev,self.plan,self.journal,self.staged,marker)
            record.unlink()
        self.assertFalse(dev.writes or dev.booted or marker.exists())

    def test_retry_readback_failure_no_boot(self):
        class Bad(MockDevice):
            def read(self,offset,length,name):
                b=super().read(offset,length,name)
                return b"\x00"+b[1:] if name=="retry-staged.bin" else b
        self.ready();dev=Bad(self.plan.image(D.OtaState.PENDING));marker=self.folder/"h29-retry-attempt.json"
        with self.assertRaises(ValueError):D.retry(dev,self.plan,self.journal,self.staged,marker)
        self.assertEqual(dev.writes,[(D.META_START,4096)]);self.assertFalse(dev.booted);self.assertTrue(marker.exists())

    def test_lcd_session_loss_stops_test(self):
        class Fake:
            def wait(self,predicate,seconds):
                self.assertion=predicate({"connected":False})
        with self.assertRaisesRegex(ValueError,"Session stopped during LCD test"):
            D.await_touches(Fake(),"session",0)

    def test_device_acceptance_denies_app_write(self):
        dev=D.Device.__new__(D.Device);dev.folder=self.folder;dev.metadata_only=True
        with self.assertRaisesRegex(ValueError,"metadata only"):
            dev.command("write-flash",hex(D.APP_START),self.folder/"app.bin")

    def test_ready_status_and_guard_failure(self):
        line="H29 state=3 ota=PENDING net=STOPPED error=0 guard_denies=0 review=READY uptime_ms=123000 heap=251000 psram=8230000"
        good=D.parse_status(line);self.assertEqual(good["review"],"READY")
        self.assertIsNone(D.parse_status(line.replace("H29","H28")))
        with self.assertRaises(ValueError):D.parse_status(line.replace("denies=0","denies=1"))
        self.assertEqual(D.parse_status(line.replace("PENDING","VALID"))["ota"],"VALID")

    def test_receipt_requires_fresh_review(self):
        receipt={**D.IDENTITY,"initialSession":"11111111-2222-4333-8444-555555555555",
                 "session":"aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee","attemptsBefore":1,"attemptsAfter":5,
                 "touches":2,"displayAck":"applied","hostStop":True,"physicalConfirmed":True,"uptime":123000}
        p=self.folder/"h29-review.json";p.write_text(json.dumps(receipt))
        with patch.object(D,"monitor",return_value=contextlib.nullcontext(object())),patch.object(D,"ready_status",return_value={"uptime":124000}):
            D.verify_review(self.folder,"COM3")
        with patch.object(D,"monitor",return_value=contextlib.nullcontext(object())),patch.object(D,"ready_status",return_value={"uptime":122000}):
            with self.assertRaises(ValueError):D.verify_review(self.folder,"COM3")
        receipt["touches"]=1;p.write_text(json.dumps(receipt))
        with patch.object(D,"monitor") as monitor:
            with self.assertRaises(ValueError):D.verify_review(self.folder,"COM3")
            monitor.assert_not_called()

    def exercise_fixture(self,answers):
        self.ready()
        first="11111111-2222-4333-8444-555555555555";second="aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee"
        def status(session,armed=False,muted=True,touches=0,ack=None):
            return {"connected":True,"sessionId":session,"armed":armed,"muted":muted,
                    "touchCount":touches,"lastDisplayAck":ack,"freeHeap":150000,"freePsram":8000000}
        states=iter([status(first),status(second),status(second,True,False),
                     status(second,True,False,0,"applied"),status(second,True,False,2,"applied"),
                     status(second,False,True,2,"applied")]);actions=[]
        class FakeOperator:
            def wait(self,predicate,seconds):
                state=next(states);assert predicate(state);return state
            def request(self,action):actions.append(action)
        class FakeSerial:
            def reset_input_buffer(self):pass
        with (patch.object(D,"Operator",return_value=FakeOperator()),
                patch.object(D,"monitor",return_value=contextlib.nullcontext(FakeSerial())),
                patch.object(D,"await_attempts",side_effect=[1,5]),patch.object(D,"await_status",return_value={"review":"HOLD_STOP"}),
                patch.object(D,"ready_status",return_value={"uptime":123000}),patch("builtins.input",side_effect=answers)):
            if answers[0]=="YES":D.exercise("COM3",self.folder,self.folder)
            else:
                with self.assertRaisesRegex(ValueError,"Physical display not confirmed"):D.exercise("COM3",self.folder,self.folder)
        return actions

    def test_exercise_records_one_greeting_and_stop(self):
        self.assertEqual(self.exercise_fixture(["YES","YES"]),["arm","greet","stop"])
        receipt=json.loads((self.folder/"h29-review.json").read_text())
        self.assertEqual(receipt["attemptsAfter"],5);self.assertEqual(receipt["touches"],2);self.assertTrue(receipt["hostStop"])

    def test_exercise_failed_confirmation_stops_without_receipt(self):
        self.assertEqual(self.exercise_fixture(["NO"]),["arm","greet","stop"])
        self.assertFalse((self.folder/"h29-review.json").exists())


if __name__=="__main__":
    print("SYNTHETIC H29 DEPLOYMENT TESTS ONLY — no USB, network or flash",flush=True)
    with contextlib.redirect_stdout(io.StringIO()):unittest.main()
