"""Mock delayed acceptance evidence tests; no serial, flash or network."""
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

TOOLS=Path(__file__).resolve().parents[1]/"tools"
sys.path.insert(0,str(TOOLS))
spec=importlib.util.spec_from_file_location("completed",TOOLS/"Finalize-H212-Completed.py")
C=importlib.util.module_from_spec(spec);spec.loader.exec_module(C)


def sample(u, state=3, ota="PENDING", net="STOPPED", denies=0, review="WAIT",error=0):
    return [f"H212 state={state} ota={ota} net={net} error={error} guard_denies={denies} review={review} uptime_ms={u} heap=249960 psram=8229872",
            C.RADIO,C.WSS]


class Tests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.folder=Path(tmp.name)
        for action in ("attempt","staged"):C.D.H.save_once(C.D.marker(self.folder,action),C.D.IDENTITY)
        self.review=C.D.marker(self.folder,"review")
        self.review.write_text(json.dumps(C.RECEIPT))
    def read(self,lines):
        with patch.object(C.D.H,"read_line",side_effect=lines):
            return C.verify_stopped(None)
    def test_exact_review(self):
        self.assertEqual(C.verify_receipt(self.folder),C.RECEIPT)
    def test_wrong_receipt(self):
        for key,value in (("poses",[]),("touches",1),("reactions",1),("hostStop",1),("uptime",600000),("session","wrong")):
            self.review.write_text(json.dumps({**C.RECEIPT,key:value}))
            with self.assertRaises(ValueError):C.verify_receipt(self.folder)
    def test_prior_attempt(self):
        C.D.H.save_once(C.D.marker(self.folder,"accept-attempt"),C.D.IDENTITY)
        with self.assertRaises(ValueError):C.verify_receipt(self.folder)
    def test_two_samples(self):
        self.assertEqual(self.read(sample(730000)+sample(732000)),732000)
    def test_state_and_uptime_refused(self):
        for lines in (sample(1000),sample(730000,state=2),sample(730000,ota="VALID"),sample(730000,net="CONNECTED"),
                      sample(730000,denies=1),sample(730000,error=1),sample(730000,review="READY"),
                      sample(740000)+sample(739000),["H29 reboot"]):
            with self.assertRaises(ValueError):self.read(lines)
    def test_radio_and_transport_counters(self):
        for i in (1,2):
            lines=sample(730000);lines[i]+=" changed"
            with self.assertRaises(ValueError):self.read(lines)

if __name__=="__main__":unittest.main()
