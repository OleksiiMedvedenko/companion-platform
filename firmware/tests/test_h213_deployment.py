"""Synthetic-only scoped deployment / observer checks; no device or socket."""
import importlib.util
from pathlib import Path
import tempfile
import sys
import unittest
from unittest.mock import patch
import uuid

TOOLS=Path(__file__).resolve().parents[1]/"tools"
sys.path.insert(0,str(TOOLS))
from H29ImagePlan import ImagePlan, OtaState, ota_record, APP_START, META_START, META_END, FLASH

spec=importlib.util.spec_from_file_location("deploy",TOOLS/"Deploy-H213-Effects.py")
D=importlib.util.module_from_spec(spec);spec.loader.exec_module(D)

class Mock:
    def __init__(self,data):
        self.data=bytearray(data);self.writes=[];self.booted=False;self.bad=False
    def read(self,offset,length,name):
        b=bytes(self.data[offset:offset+length])
        return b[:-1]+bytes([b[-1]^1]) if self.bad and name=="staged.bin" else b
    def write(self,offset,b,name):
        self.writes.append((offset,len(b)));self.data[offset:offset+len(b)]=b
    def boot(self):self.booted=True

class Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        old=bytearray(b"\xff"*FLASH)
        old[0xD000:META_END]=ota_record(1,OtaState.VALID)+ota_record(2,OtaState.VALID)
        old[0x62e000:0x62f000]=b"\x7b"*4096
        cls.previous=bytes(old)
        cls.plan=ImagePlan(cls.previous,b"\xe9"+b"n"*(D.P.APP_SIZE-1))

    def test_scoped_exact_install_and_restore(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp);dev=Mock(self.previous)
            D.install(dev,self.plan,folder)
            self.assertEqual(bytes(dev.data),self.plan.image(OtaState.NEW))
            self.assertEqual(dev.writes,[(APP_START,D.APP_END-APP_START),(META_START,META_END-META_START)])
            self.assertTrue(dev.booted)
            with self.assertRaises(ValueError):D.install(dev,self.plan,folder)
            dev.booted=False
            D.restore(dev,self.previous,folder)
            self.assertEqual(bytes(dev.data),self.previous)
            self.assertTrue(dev.booted)

    def test_live_mismatch_and_failed_readback(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp);dev=Mock(self.previous[:-1]+b"\x00")
            with self.assertRaises(ValueError):D.install(dev,self.plan,folder)
            self.assertFalse(dev.writes);self.assertFalse(dev.booted)
            dev=Mock(self.previous);dev.bad=True
            with self.assertRaises(ValueError):D.install(dev,self.plan,folder)
            self.assertFalse(dev.booted)
            self.assertTrue(D.marker(folder,"attempt").exists())
            self.assertFalse(D.marker(folder,"staged").exists())

    def test_protected_byte_restore_refused(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp);dev=Mock(self.plan.image(OtaState.PENDING))
            D.H.save_once(D.marker(folder,"attempt"),D.IDENTITY)
            dev.data[D.APP_END]^=1
            with self.assertRaises(ValueError):D.restore(dev,self.previous,folder)
            self.assertFalse(dev.writes);self.assertFalse(dev.booted)

    def test_adapter_guard(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(D.subprocess,"check_output",return_value="esptool v5.7.0") as call:
            folder=Path(tmp).resolve();dev=D.Device("COM3",folder)
            for args in (("write-flash","0x20000",str(folder/"x")),("erase-flash",),
                         ("flash-id","--after","hard-reset"),("read-flash","0","0x1",str(folder/"x"))):
                with self.assertRaises(ValueError):dev.command(*args)
            self.assertEqual(call.call_count,1)
            p=folder/"app.bin";p.write_bytes(b"\xff"*(D.APP_END-APP_START))
            dev.command("write-flash",hex(APP_START),str(p))
            self.assertIn("no-reset",call.call_args.args[0])
            p.write_bytes(b"x")
            with self.assertRaises(ValueError):dev.command("write-flash",hex(APP_START),str(p))

    def status(self,**changes):
        return dict(connected=True,sessionId=self.session,armed=False,muted=True,touchCount=0,lcdReactionsApplied=0,
            expressionsSupported=True,expressionReady=False,lastExpression=None)|changes

    def test_manual_observation(self):
        self.session=str(uuid.uuid4());obs=D.Observation()
        obs.update(self.status())
        for pose in D.POSES:
            obs.update(self.status(armed=True,muted=False,lastExpression={"pose":pose,"result":"awaitingAck"}))
            self.assertNotIn(pose,obs.poses)
            obs.update(self.status(armed=True,muted=False,lastExpression={"pose":pose,"result":"applied"}))
        self.assertFalse(obs.complete())
        obs.update(self.status(armed=True,muted=False,touchCount=2,lcdReactionsApplied=2))
        obs.update(self.status(touchCount=2,lcdReactionsApplied=2))
        self.assertTrue(obs.complete())
        obs.update(self.status(armed=True,muted=False,touchCount=2,lcdReactionsApplied=2))
        self.assertFalse(obs.complete())

    def test_manual_session_and_readonly_guard(self):
        self.session=str(uuid.uuid4());obs=D.Observation()
        with self.assertRaises(ValueError):obs.update(self.status(armed=True))
        obs.update(self.status())
        with self.assertRaises(ValueError):obs.update(self.status(sessionId=str(uuid.uuid4())))
        op=object.__new__(D.Observer)
        with self.assertRaises(ValueError):op.call("arm",self.session)

if __name__=="__main__":
    print("SYNTHETIC H213 DEPLOYMENT/OBSERVATION TESTS ONLY — no USB, network or flash")
    unittest.main()
