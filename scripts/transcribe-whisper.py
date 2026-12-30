"""Offline, bounded PCM transcription worker. Audio stays in memory."""
import base64
import io
import json
import os
from pathlib import Path
import sys
import wave

MAX_BYTES = 480044
LANGUAGES = {"uk": "uk-UA", "pl": "pl-PL", "en": "en-US"}


def select_language(probabilities):
    """Accept automatic detection only with a clear supported-language lead."""
    overall = max((score for _, score in (probabilities or [])), default=0)
    ranked = sorted(((code, score) for code, score in (probabilities or [])
                     if code in LANGUAGES), key=lambda item: item[1], reverse=True)
    if not ranked:
        return None
    code, score = ranked[0]
    runner_up = ranked[1][1] if len(ranked) > 1 else 0
    return code if score >= 0.25 and score >= overall * 0.8 and score >= runner_up * 1.3 else None


def select_slavic_language(scores, probabilities=()):
    """Compare Ukrainian and Polish decoding scores. For a tie, ask how the voice sounded."""
    ranked = sorted(((code, score) for code, score in scores.items()
                     if code in ("uk", "pl") and score is not None), key=lambda item: item[1], reverse=True)
    if len(ranked) != 2:
        return None
    if ranked[0][1] - ranked[1][1] >= 0.15:
        return ranked[0][0]
    # Short Ukrainian words are often heard as Russian. That is never an output language, but it speaks against Polish.
    heard = dict(probabilities or ())
    eastern, polish = sum(heard.get(code, 0) for code in ("uk", "ru", "be")), heard.get("pl", 0)
    if eastern >= 0.25 and eastern >= polish * 3:
        return "uk"
    return "pl" if polish >= 0.25 and polish >= eastern * 3 else None


def decode_candidate(model, audio, language, options):
    segments, _ = model.transcribe(audio, language=language, **options)
    segments = [segment for segment in segments if segment.no_speech_prob < 0.6]
    if not segments:
        return [], None
    return segments, sum(segment.avg_logprob for segment in segments) / len(segments)


def transcribe(model, np, line, beam=1):
    if len(line) > 650000:
        raise ValueError("Request too large")
    request = json.loads(line)
    language = request["language"]
    if language not in ("auto", "uk", "pl", "en"):
        raise ValueError("Unsupported language")
    data = base64.b64decode(request["wav"], validate=True)
    if not 44 <= len(data) <= MAX_BYTES:
        raise ValueError("Invalid audio size")
    with wave.open(io.BytesIO(data), "rb") as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate(), wav.getcomptype()) != (1, 2, 16000, "NONE"):
            raise ValueError("Expected mono 16 kHz PCM16")
        frames = wav.getnframes()
        if not 0 < frames <= 240000:
            raise ValueError("Invalid duration")
        pcm = wav.readframes(frames)
        if len(pcm) != frames * 2:
            raise ValueError("Truncated audio")
    audio = np.frombuffer(pcm, dtype="<i2").astype(np.float32) / 32768.0
    # A wider search hears better, for example "мій кактус" instead of "ми яктус". On the processor it is too slow for Auto.
    options = dict(beam_size=3 if language == "uk" else beam, vad_filter=True,
                   condition_on_previous_text=False, max_new_tokens=128)
    segments, info = model.transcribe(audio, language=None if language == "auto" else language, **options)
    if language == "auto":
        if info.language in ("uk", "pl", "ru", "be"):
            candidates = {code: decode_candidate(model, audio, code, options) for code in ("uk", "pl")}
            language = select_slavic_language({code: value[1] for code, value in candidates.items()},
                                              info.all_language_probs)
            if language is None:
                return {"error": "language_uncertain"}
            segments = candidates[language][0]
        else:
            language = select_language(info.all_language_probs)
            if language is None:
                return {"error": "language_uncertain"}
            if language != info.language:
                segments, _ = model.transcribe(audio, language=language, **options)
    text = " ".join(segment.text.strip() for segment in segments
                    if segment.no_speech_prob < 0.6).strip()[:600]
    confidence = (dict(info.all_language_probs or []).get(language, 0)
                  if request["language"] == "auto" else 1.0)
    return {"text": text, "locale": LANGUAGES[language], "confidence": float(confidence)}


def main():
    root = Path(sys.argv[1]).resolve()
    os.environ["HF_HUB_OFFLINE"] = "1"
    os.environ["TEMP"] = os.environ["TMP"] = str(root / "test-tmp")
    turbo = root / "stt-gpu" / "turbo"
    libraries = sorted(Path(sys.prefix).glob("Lib/site-packages/nvidia/*/bin"))
    for folder in libraries:
        os.add_dll_directory(str(folder))
        os.environ["PATH"] = f"{folder};{os.environ['PATH']}"
    import numpy as np
    from faster_whisper import WhisperModel

    model, beam = None, 3
    if libraries and (turbo / "model.bin").is_file():
        try:
            model = WhisperModel(str(turbo), device="cuda", compute_type="int8_float16", local_files_only=True)
            list(model.transcribe(np.zeros(16000, dtype=np.float32), language="uk")[0])
        except Exception:
            model = None
    if model is None:
        beam = 1
        model = WhisperModel(str(root / "whisper-small"), device="cpu", compute_type="int8",
                             cpu_threads=4, local_files_only=True)
    print("READY", flush=True)
    for line in sys.stdin.buffer:
        try:
            response = transcribe(model, np, line, beam)
        except Exception:
            response = {"error": True}
        del line
        print(json.dumps(response, ensure_ascii=True), flush=True)


if __name__ == "__main__":
    main()
