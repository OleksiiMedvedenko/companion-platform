"""Local speech worker. Text enters on stdin; WAV leaves on stdout."""
import io
import sys
import wave


def main():
    from piper_tts import PiperVoice, SynthesisConfig

    text = sys.stdin.buffer.read(2401)
    if not text or len(text) > 2400:
        raise ValueError("Invalid input size")
    phrase = text.decode("utf-8").strip()
    if not phrase or len(phrase) > 600:
        raise ValueError("Invalid text")
    locale = sys.argv[2]
    if locale not in ("uk-UA", "pl-PL", "en-US"):
        raise ValueError("Unsupported locale")
    speed = float(sys.argv[3])
    speaker = int(sys.argv[4])
    if not 0.5 <= speed <= 2.0 or not -1 <= speaker <= 10000:
        raise ValueError("Invalid voice settings")
    voice = PiperVoice.load(sys.argv[1])
    output = io.BytesIO()
    with wave.open(output, "wb") as wav:
        voice.synthesize_wav(phrase, wav, syn_config=SynthesisConfig(
            length_scale=1 / speed, speaker_id=None if speaker == -1 else speaker))
    data = output.getvalue()
    if len(data) > 8 * 1024 * 1024:
        raise ValueError("Audio too large")
    sys.stdout.buffer.write(data)


if __name__ == "__main__":
    try:
        main()
    except Exception:
        sys.exit(1)
