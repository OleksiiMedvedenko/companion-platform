"""Exercise the read-only H3 inventory without accessing hardware."""

import importlib.util
import unittest
from pathlib import Path
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location(
    "h3_sdk_review", Path(__file__).resolve().parents[1] / "tools/Inspect-KoKoH3-Sdk.py"
)
review = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(review)


class SdkReviewTests(unittest.TestCase):
    def test_missing_files_fail_closed(self):
        with patch.object(Path, "is_file", return_value=False):
            result = review.inspect(Path("missing"))
        self.assertFalse(result["passed"])
        self.assertFalse(any(result["camera_api"].values()))

    def test_matching_hashes_and_api_are_required(self):
        with patch.object(Path, "is_file", return_value=True), \
             patch.object(review, "sha256", side_effect=lambda path: review.FILES[
                 next(key for key in review.FILES if path.as_posix().endswith(key))]), \
             patch.object(Path, "read_text", return_value=" ".join(review.CAMERA_API)):
            self.assertTrue(review.inspect(Path("sdk"))["passed"])
        with patch.object(Path, "is_file", return_value=True), \
             patch.object(review, "sha256", return_value="changed"), \
             patch.object(Path, "read_text", return_value=" ".join(review.CAMERA_API)):
            self.assertFalse(review.inspect(Path("sdk"))["passed"])

    def test_missing_api_fails_even_with_matching_hashes(self):
        with patch.object(Path, "is_file", return_value=True), \
             patch.object(review, "sha256", side_effect=lambda path: review.FILES[
                 next(key for key in review.FILES if path.as_posix().endswith(key))]), \
             patch.object(Path, "read_text", return_value=""):
            self.assertFalse(review.inspect(Path("sdk"))["passed"])


if __name__ == "__main__":
    unittest.main()
