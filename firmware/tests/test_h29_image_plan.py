"""Synthetic 16 MiB image tests only; no file/USB access or deployment."""
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from H29ImagePlan import (ImagePlan, OtaState, ota_record, FLASH, APP_START, META_START, META_END)


class PlanTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        old=bytearray(b"\x7A"*FLASH)
        old[0xD000:META_END]=ota_record(1,OtaState.VALID)+ota_record(2,OtaState.VALID)
        cls.original=bytes(old)
        cls.app=b"\xE9"+b"\xAC"*5000
        cls.plan=ImagePlan(cls.original,cls.app)
        cls.pending=cls.plan.image(OtaState.PENDING)

    def test_exact_metadata_only_acceptance(self):
        sector,expected=self.plan.accept(self.pending)
        self.assertEqual(len(sector),4096)
        self.assertEqual(sector,ota_record(2,OtaState.VALID))
        self.assertEqual(expected[:META_START],self.pending[:META_START])
        self.assertEqual(expected[META_END:],self.pending[META_END:])
        self.assertEqual(expected[APP_START:APP_START+len(self.app)],self.app)

    def test_no_new_valid_or_aborted_acceptance(self):
        for state in (OtaState.NEW,OtaState.VALID,4):
            mutated=bytearray(self.pending);mutated[META_START:META_END]=ota_record(2,state)
            with self.assertRaises(ValueError):self.plan.accept(bytes(mutated))

    def test_no_mutated_app_padding_or_protected_acceptance(self):
        for address in (0x9000,0xD000,APP_START,APP_START+len(self.app),self.plan.app_end,FLASH-1):
            mutated=bytearray(self.pending);mutated[address]^=1
            with self.assertRaises(ValueError):self.plan.accept(bytes(mutated))

    def test_restore_exact_even_after_partial_candidate_write(self):
        mutated=bytearray(self.pending);mutated[APP_START]^=1
        app,sector,full=self.plan.restore(bytes(mutated))
        self.assertEqual(app,self.original[APP_START:self.plan.app_end])
        self.assertEqual(sector,self.original[META_START:META_END]);self.assertEqual(full,self.original)

    def test_restore_refuses_protected_delta(self):
        mutated=bytearray(self.pending);mutated[0x9000]^=1
        with self.assertRaises(ValueError):self.plan.restore(bytes(mutated))

    def test_wrong_app_or_baseline(self):
        for app in (b"",b"\x00",b"\xE9"*(0x4F0000+1)):
            with self.assertRaises(ValueError):ImagePlan(self.original,app)
        with self.assertRaises(ValueError):ImagePlan(self.pending,self.app)


if __name__=="__main__":unittest.main()
