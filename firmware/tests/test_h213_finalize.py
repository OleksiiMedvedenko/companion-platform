"""Synthetic-only tests of exact completed H213 acceptance."""
import importlib.util
import json
from pathlib import Path
import tempfile
import sys
import unittest
from unittest.mock import patch
import uuid

TOOLS=Path(__file__).resolve().parents[1]/"tools"
sys.path.insert(0,str(TOOLS))
spec=importlib.util.spec_from_file_location("finalize",TOOLS/"Finalize-H213-Completed.py")
F=importlib.util.module_from_spec(spec);spec.loader.exec_module(F)
D=F.D
from H29ImagePlan import ImagePlan, OtaState, ota_record

def record():
    return {**D.IDENTITY,"session":str(uuid.uuid4()),"poses":sorted(D.POSES),"touches":2,"reactions":2,
            "hostStop":True,"readyUptime":F.READY_UPTIME,"radio":"H213 radio attempts=1 assoc=1 ip=1 disconnects=0 reason=0 ip_timeouts=0 start=0 reconnect=0 stop=0",
            "wss":"H213 wss tcp=1 tls=1 ws=1 sessions=1 failures=0 stage=OPEN code=0 flags=00000000",
            "visualConfirmation":"owner not yet recorded"}

def samples(r,uptime,review):
    return [f"H213 state=3 ota=PENDING net=STOPPED error=0 guard_denies=0 review={review} uptime_ms={uptime} heap=200000 psram=8000000",r["radio"],r["wss"]]

class Mock:
    def __init__(self,data):self.data=bytearray(data);self.writes=[];self.booted=False
    def read(self,offset,length,name):return bytes(self.data[offset:offset+length])
    def write(self,offset,b,name):self.data[offset:offset+len(b)]=b;self.writes.append((offset,len(b)))
    def boot(self):self.booted=True

class Tests(unittest.TestCase):
    def test_receipt_requires_complete_exact_observation(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp)
            for name in ("attempt","staged"):D.H.save_once(D.marker(folder,name),D.IDENTITY)
            r=record();p=D.marker(folder,"observation")
            p.write_text(json.dumps(r))
            digest=D.P.sha(json.dumps(r,sort_keys=True,separators=(",",":")).encode())
            with patch.object(F,"OBSERVATION_HASH",digest):
                self.assertEqual(F.receipt(folder),r)
                for key,val in (("readyUptime",174474),("poses",[]),("hostStop",False),("reactions",1),("radio","invalid")):
                    p.write_text(json.dumps(r|{key:val}))
                    with self.assertRaises(ValueError):F.receipt(folder)

    def test_stopped_samples_before_and_after_deadline(self):
        r=record()
        for u,review in ((175000,"READY"),(601000,"WAIT")):
            with patch.object(D.H,"read_line",side_effect=samples(r,u,review)+samples(r,u+2000,review)):
                self.assertEqual(F.verify_stopped(None,r),u+2000)

    def test_changed_counters_or_reset_refused(self):
        r=record()
        for lines in (samples(r,601000,"WAIT")+samples(r|{"wss":r["wss"].replace("sessions=1","sessions=2")},603000,"WAIT"),
                      samples(r,1000,"READY"),samples(r,601000,"READY")):
            with patch.object(D.H,"read_line",side_effect=lines):
                with self.assertRaises(ValueError):F.verify_stopped(None,r)

    def test_exact_metadata_only(self):
        old=bytearray(b"\xff"*D.FLASH)
        old[0xd000:D.META_END]=ota_record(1,OtaState.VALID)+ota_record(2,OtaState.VALID)
        plan=ImagePlan(bytes(old),b"\xe9"+b"n"*(D.P.APP_SIZE-1))
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp)
            for state in (OtaState.NEW,OtaState.VALID):
                dev=Mock(plan.image(state))
                with self.assertRaises(ValueError):F.accept(dev,plan,folder,record(),601000)
                self.assertFalse(dev.writes)
            dev=Mock(plan.image(OtaState.PENDING));F.accept(dev,plan,folder,record(),601000)
            self.assertEqual(dev.writes,[(D.META_START,D.META_END-D.META_START)])
            self.assertEqual(bytes(dev.data),plan.image(OtaState.VALID));self.assertTrue(dev.booted)
            with self.assertRaises(ValueError):F.accept(dev,plan,folder,record(),601000)
if __name__=="__main__":unittest.main()
