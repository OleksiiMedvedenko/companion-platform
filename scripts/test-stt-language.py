"""Regression tests for automatic language selection."""
import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("whisper_worker", Path(__file__).with_name("transcribe-whisper.py"))
worker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(worker)


class LanguageTests(unittest.TestCase):
    def test_supported_clear_language(self):
        self.assertEqual(worker.select_language([("uk", 0.8), ("pl", 0.1)]), "uk")
        self.assertEqual(worker.select_language([("pl", 0.8), ("en", 0.1)]), "pl")
        self.assertEqual(worker.select_language([("en", 0.8), ("uk", 0.1)]), "en")

    def test_uncertain_or_unsupported_language(self):
        for probabilities in (None, [], [("uk", 0.35), ("pl", 0.33)],
                              [("ru", 0.8), ("uk", 0.15)], [("uk", 0.1)]):
            with self.subTest(probabilities=probabilities):
                self.assertIsNone(worker.select_language(probabilities))


if __name__ == "__main__":
    unittest.main()
