import importlib.util
from pathlib import Path
import unittest

SPEC = importlib.util.spec_from_file_location(
    "h3_sccb", Path(__file__).resolve().parents[1] / "tools/Review-KoKoH3-Sccb.py"
)
review = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(review)


class SccbReviewTests(unittest.TestCase):
    def test_frame_path_rejects_direct_bus_calls(self):
        graph = {"esp_camera_fb_get": {"cam_take"}, "cam_take": set(), "esp_camera_fb_return": set()}
        self.assertEqual(review.frame_bus_calls(graph), [])
        graph["cam_take"].add("SCCB_Read")
        self.assertEqual(review.frame_bus_calls(graph), ["SCCB_Read"])
        with self.assertRaises(ValueError):
            review.frame_bus_calls({})

    def test_ownership_guard_requires_flag_and_branch(self):
        disassembly = ("00000000 <SCCB_Deinit>:\n.literal.SCCB_Deinit+0x10\n"
                       "l8ui\nbeqz\nR_XTENSA_ASM_EXPAND i2c_del_master_bus\n")
        relocations = ("RELOCATION RECORDS FOR [.literal.SCCB_Deinit]:\n"
                       "00000010 R_XTENSA_32 .bss.sccb_owns_i2c_port\n")
        self.assertTrue(review.ownership_evidence(disassembly, relocations))
        self.assertFalse(review.ownership_evidence(disassembly.replace("beqz", "nop"), relocations))
        self.assertFalse(review.ownership_evidence(disassembly, relocations.replace("owns", "other")))

    def test_lifecycle_calls_are_reported(self):
        graph = {name: set(calls) for name, calls in review.EXPECTED.items()}
        self.assertIn("i2c_del_master_bus", review.lifecycle_calls(graph)["SCCB_Deinit"])

    def test_missing_or_changed_lifecycle_requires_review(self):
        graph = {name: set(calls) for name, calls in review.EXPECTED.items()}
        graph["SCCB_Deinit"].remove("i2c_del_master_bus")
        with self.assertRaises(ValueError):
            review.lifecycle_calls(graph)
        with self.assertRaises(ValueError):
            review.lifecycle_calls({})
        graph = {name: set(calls) for name, calls in review.EXPECTED.items()}
        graph["SCCB_Use_Port"].add("i2c_del_master_bus")
        with self.assertRaises(ValueError):
            review.lifecycle_calls(graph)
