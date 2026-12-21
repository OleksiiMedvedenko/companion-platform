import importlib.util
from pathlib import Path
import unittest

SPEC = importlib.util.spec_from_file_location(
    "h3_sccb", Path(__file__).resolve().parents[1] / "tools/Review-KoKoH3-Sccb.py"
)
review = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(review)


class SccbReviewTests(unittest.TestCase):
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
