"""Offline HolosTTS worker. One JSON request and WAV response per line."""
import base64
import contextlib
import io
import json
import os
from pathlib import Path
import sys
import re

REVISION = "5d40fbaa99e55ebd3359a161bc86728ffdbd5c5f"


ONES = "нуль один два три чотири п'ять шість сім вісім дев'ять десять одинадцять дванадцять тринадцять чотирнадцять п'ятнадцять шістнадцять сімнадцять вісімнадцять дев'ятнадцять".split()
TENS = "двадцять тридцять сорок п'ятдесят шістдесят сімдесят вісімдесят дев'яносто".split()
HUNDREDS = "сто двісті триста чотириста п'ятсот шістсот сімсот вісімсот дев'ятсот".split()
# Genitive ordinals for dates and years: "24 серпня", "1991 року".
ORDINALS = dict(zip(ONES[1:20] + TENS + HUNDREDS, (
    "першого другого третього четвертого п'ятого шостого сьомого восьмого дев'ятого десятого одинадцятого дванадцятого "
    "тринадцятого чотирнадцятого п'ятнадцятого шістнадцятого сімнадцятого вісімнадцятого дев'ятнадцятого "
    "двадцятого тридцятого сорокового п'ятдесятого шістдесятого сімдесятого вісімдесятого дев'яностого "
    "сотого двохсотого трьохсотого чотирьохсотого п'ятисотого шестисотого семисотого восьмисотого дев'ятисотого").split()))
MONTHS = "січня|лютого|березня|квітня|травня|червня|липня|серпня|вересня|жовтня|листопада|грудня"


def number_words(number, feminine=False):
    words = []
    for size, one, few, many in ((10 ** 9, "мільярд", "мільярди", "мільярдів"),
                                 (10 ** 6, "мільйон", "мільйони", "мільйонів"), (1000, "тисяча", "тисячі", "тисяч")):
        count, number = divmod(number, size)
        if count:
            if count > 1:
                words += number_words(count, size == 1000)
            tail = 0 if 10 < count % 100 < 20 else count % 10
            words.append(one if tail == 1 else few if 2 <= tail <= 4 else many)
    if number >= 100:
        words.append(HUNDREDS[number // 100 - 1])
        number %= 100
    if number >= 20:
        words.append(TENS[number // 10 - 2])
        number %= 10
    if number or not words:
        words.append({1: "одна", 2: "дві"}.get(number, ONES[number]) if feminine else ONES[number])
    return words


def spoken_numbers(text):
    """The voice skips digits, so write them as words."""
    def say(match, ordinal=False, ending=None):
        if len(match[1]) > 12:
            return " ".join(ONES[int(digit)] for digit in match[1])
        words = number_words(int(match[1]))
        if ordinal and int(match[1]) == 2000:
            words = ["двотисячного"]
        elif ordinal and words[-1] in ORDINALS:
            words[-1] = ORDINALS[words[-1]]
        if ordinal:
            if ending:
                words[-1] = words[-1].removesuffix("ого").removesuffix("ього") + ending
        return " ".join(words)

    text = re.sub(r"(?<=\d)[ \u00a0\u202f](?=\d{3}(?!\d))", "", text)
    text = re.sub(r"(?i)(?<=\bо )([1-9]|1\d|2[0-3]):(?=\d{2}\b)", lambda m: say(m, True, "ій") + " ", text)
    text = re.sub(r"(?<=ій )(\d{2})\b", lambda m: "" if m[1] == "00" else ("нуль " if m[1][0] == "0" else "") + " ".join(number_words(int(m[1]), True)), text)
    text = re.sub(r"\b(\d{1,2}):(\d{2})\b", lambda m: " ".join(
        number_words(int(m[1]), True) + (["нуль"] if m[2][0] == "0" and m[2] != "00" else [])
        + (number_words(int(m[2]), True) if m[2] != "00" else ["рівно"])), text)
    text = re.sub(rf"\b(\d+)(?= (?:року|{MONTHS})\b)", lambda m: say(m, True), text)
    text = re.sub(r"\b(\d+)(?= році\b)", lambda m: say(m, True, "ому"), text)
    text = re.sub(r"(\d+)[.,](\d+)", lambda m: f"{' '.join(number_words(int(m[1])))} кома {' '.join(ONES[int(d)] for d in m[2]) if m[2][0] == '0' or len(m[2]) > 3 else ' '.join(number_words(int(m[2])))}", text)
    text = re.sub(r"(\d) ?%", r"\1 відсотків", text)
    return re.sub(r"(\d+)", say, text)


def speech_parts(text, limit=150):
    text = text.strip()
    while len(text) > limit:
        breaks = [m.end() for m in re.finditer(r"[.!?…](?=\s)|\n", text[:limit + 1])
                  if 30 <= m.end() <= limit]
        cut = breaks[-1] if breaks else text.rfind(" ", 30, limit + 1)
        if cut < 0:
            cut = limit
        yield text[:cut].strip()
        text = text[cut:].lstrip()
    if text:
        yield text


def main():
    root = Path(sys.argv[1]).resolve()
    if not root.is_dir():
        raise ValueError("Missing local data directory")
    for key, directory in {
        "APPDATA": "tts-appdata", "STANZA_RESOURCES_DIR": "stanza-data",
        "HF_HOME": "hf-cache", "TORCH_HOME": "torch-cache",
        "XDG_CACHE_HOME": "cache", "NUMBA_CACHE_DIR": "numba-cache",
    }.items():
        os.environ[key] = str(root / directory)
    os.environ["TEMP"] = os.environ["TMP"] = str(root / "test-tmp")
    os.environ["HF_HUB_OFFLINE"] = "1"
    os.environ["TRANSFORMERS_OFFLINE"] = "1"
    os.environ["OPENBLAS_NUM_THREADS"] = "2"
    bundle = (root / "hf-cache" / "hub" / "models--patriotyk--HolosTTS" /
              "snapshots" / REVISION / "onnx")
    if not (bundle / "holos_onnx.json").is_file():
        raise FileNotFoundError("Missing pinned HolosTTS bundle")

    protocol = sys.stdout
    with contextlib.redirect_stdout(sys.stderr):
        from holos_onnx import HolosTTS
        from ipa_uk import ipa
        from ukrainian_word_stress import Stressifier
        import soundfile as sf

        model = HolosTTS(str(bundle), providers=["CPUExecutionProvider"])
        stress = Stressifier()
        voice = "Speaker_84"
        if voice not in model.list_voices():
            raise ValueError("Selected voice is unavailable")
    protocol.write("READY\n")
    protocol.flush()
    for line in sys.stdin:
        try:
            if len(line) > 5000:
                raise ValueError("Request too large")
            request = json.loads(line)
            text = request["text"]
            if not isinstance(text, str) or not text.strip() or len(text) > 600:
                raise ValueError("Invalid text")
            with contextlib.redirect_stdout(sys.stderr):
                buffer = io.BytesIO()
                with sf.SoundFile(buffer, mode="w", samplerate=model.sample_rate, channels=1,
                                  format="WAV", subtype="PCM_16") as output:
                    for part in speech_parts(spoken_numbers(text)):
                        phonemes = ipa(stress(part))
                        if not phonemes.strip():
                            continue
                        audio = model.generate(phonemes, voice=voice, speed=1.1)
                        output.write(audio)
                        if output.tell() * 2 + 44 > 8 * 1024 * 1024:
                            raise ValueError("Audio too large")
                    if not output.tell():
                        raise ValueError("Empty audio")
                wav = buffer.getvalue()
            if len(wav) > 8 * 1024 * 1024:
                raise ValueError("Audio too large")
            response = {"wav": base64.b64encode(wav).decode("ascii")}
        except Exception:
            response = {"error": True}
        protocol.write(json.dumps(response, ensure_ascii=True) + "\n")
        protocol.flush()


if __name__ == "__main__":
    main()
