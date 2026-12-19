"""Synthetic write-boundary tests; no serial, esptool, network or flash."""
import importlib.util
from pathlib import Path
import sys
import tempfile
import unittest

TOOLS=Path(__file__).resolve().parents[1]/"tools"
sys.path.insert(0,str(TOOLS))
spec=importlib.util.spec_from_file_location("deploy",TOOLS/"Deploy-H212-Expressions.py")
D=importlib.util.module_from_spec(spec);spec.loader.exec_module(D)
from H29ImagePlan import ImagePlan, ota_record
from H212ImagePlan import UpgradePlan


class MockDevice:
    def __init__(self,data,fail=""):
        self.data=bytearray(data);self.writes=[];self.booted=False;self.fail=fail
    def read(self,offset,length,name):
        b=bytes(self.data[offset:offset+length])
        return bytes([b[0]^1])+b[1:] if name==self.fail else b
    def write(self,offset,data,name):
        self.writes.append((offset,len(data)));self.data[offset:offset+len(data)]=data
    def boot(self):self.booted=True


class Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        h1=bytearray(b"\xff"*D.FLASH)
        h1[0xd000:D.META_END]=ota_record(1,2)+ota_record(2,2)
        old=b"\xe9"+b"o"*1168703
        cls.previous=ImagePlan(bytes(h1),old).image(D.OtaState.VALID)
        cls.plan=UpgradePlan(bytes(h1),old,cls.previous,b"\xe9"+b"n"*1169135)
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.folder=Path(tmp.name)
    def marks(self):
        for m in ("attempt","staged"):D.H.save_once(D.marker(self.folder,m),D.IDENTITY)
    def test_exact_install(self):
        dev=MockDevice(self.previous)
        D.install(dev,self.plan,self.folder)
        self.assertEqual(dev.writes,[(D.APP_START,D.APP_END-D.APP_START),(D.META_START,4096)])
        self.assertEqual(dev.data,self.plan.image(D.OtaState.NEW));self.assertTrue(dev.booted)
        with self.assertRaises(ValueError):D.install(dev,self.plan,self.folder)
    def test_wrong_live(self):
        dev=MockDevice(self.plan.image(D.OtaState.PENDING))
        with self.assertRaises(ValueError):D.install(dev,self.plan,self.folder)
        self.assertFalse(dev.writes or dev.booted)
    def test_bad_app_readback(self):
        dev=MockDevice(self.previous,"app-readback.bin")
        with self.assertRaises(ValueError):D.install(dev,self.plan,self.folder)
        self.assertEqual(len(dev.writes),1);self.assertFalse(dev.booted)
    def test_bad_full_readback(self):
        dev=MockDevice(self.previous,"staged.bin")
        with self.assertRaises(ValueError):D.install(dev,self.plan,self.folder)
        self.assertFalse(dev.booted or D.marker(self.folder,"staged").exists())
    def test_exact_accept(self):
        self.marks();dev=MockDevice(self.plan.image(D.OtaState.PENDING))
        D.accept(dev,self.plan,self.folder)
        self.assertEqual(dev.writes,[(D.META_START,4096)])
        self.assertEqual(dev.data,self.plan.image(D.OtaState.VALID));self.assertTrue(dev.booted)
    def test_accept_new_refused(self):
        self.marks();dev=MockDevice(self.plan.image(D.OtaState.NEW))
        with self.assertRaises(ValueError):D.accept(dev,self.plan,self.folder)
        self.assertFalse(dev.writes or dev.booted)
    def test_restore_exact(self):
        self.marks();dev=MockDevice(self.plan.image(D.OtaState.PENDING))
        D.restore(dev,self.previous,self.folder)
        self.assertEqual(dev.data,self.previous);self.assertTrue(dev.booted)
        self.assertEqual(dev.writes,[(D.APP_START,D.APP_END-D.APP_START),(D.META_START,4096)])
    def test_restore_protected_byte_refused(self):
        self.marks();dev=MockDevice(self.plan.image(D.OtaState.PENDING));dev.data[D.APP_END]^=1
        with self.assertRaises(ValueError):D.restore(dev,self.previous,self.folder)
        self.assertFalse(dev.writes or dev.booted)
    def test_ready_only_current_stopped_pending(self):
        r=dict(state=3,ota="PENDING",net="STOPPED",review="READY",uptime=100)
        self.assertTrue(D.ready(r))
        for k,v in (("state",2),("ota","VALID"),("review","WAIT"),("uptime",600000)):
            self.assertFalse(D.ready({**r,k:v}))

if __name__=="__main__":unittest.main()
