"""Regression tests for automatic language selection."""
import importlib.util
import base64
import io
import json
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock
import wave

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

    def test_slavic_candidate_scores(self):
        self.assertEqual(worker.select_slavic_language({"uk": -0.53, "pl": -0.83}), "uk")
        self.assertEqual(worker.select_slavic_language({"uk": -0.71, "pl": -0.26}), "pl")
        self.assertIsNone(worker.select_slavic_language({"uk": -0.5, "pl": -0.55}))
        self.assertIsNone(worker.select_slavic_language({"uk": None, "pl": -0.3}))

    def test_close_scores_follow_the_sound(self):
        close = {"uk": -0.36, "pl": -0.47}
        self.assertEqual(worker.select_slavic_language(close, [("ru", 0.56), ("uk", 0.23), ("pl", 0.04)]), "uk")
        self.assertEqual(worker.select_slavic_language(close, [("pl", 0.97), ("ru", 0.01)]), "pl")
        self.assertIsNone(worker.select_slavic_language(close, [("pl", 0.40), ("ru", 0.25)]))
        self.assertIsNone(worker.select_slavic_language(close, [("id", 0.9), ("uk", 0.05)]))

    def test_auto_compares_candidates_when_detector_reports_russian(self):
        audio = io.BytesIO()
        with wave.open(audio, "wb") as wav:
            wav.setparams((1, 2, 16000, 0, "NONE", "not compressed"))
            wav.writeframes(bytes(320))
        request = json.dumps({"language": "auto", "wav": base64.b64encode(audio.getvalue()).decode()})
        model = MagicMock()
        info = SimpleNamespace(language="ru", all_language_probs=[("ru", 0.9), ("uk", 0.1)])

        def decode(_, language, **options):
            segment = SimpleNamespace(text="Привіт" if language == "uk" else "Cześć",
                no_speech_prob=0.1, avg_logprob=-0.3 if language == "uk" else -0.7)
            return iter([segment]), info

        model.transcribe.side_effect = decode
        result = worker.transcribe(model, MagicMock(), request)
        self.assertEqual(result["locale"], "uk-UA")
        self.assertEqual(result["text"], "Привіт")
        self.assertEqual([call.kwargs["beam_size"] for call in model.transcribe.call_args_list], [1, 1, 1])
        self.assertEqual([call.kwargs["language"] for call in model.transcribe.call_args_list], [None, "uk", "pl"])

    def test_explicit_ukrainian_uses_wider_search(self):
        audio = io.BytesIO()
        with wave.open(audio, "wb") as wav:
            wav.setparams((1, 2, 16000, 0, "NONE", "not compressed"))
            wav.writeframes(bytes(320))
        for language, beam in (("uk", 3), ("en", 1), ("pl", 1)):
            model = MagicMock()
            model.transcribe.return_value = ([], None)
            request = json.dumps({"language": language, "wav": base64.b64encode(audio.getvalue()).decode()})
            worker.transcribe(model, MagicMock(), request)
            self.assertEqual(model.transcribe.call_args.kwargs["beam_size"], beam)


if __name__ == "__main__":
    unittest.main()
