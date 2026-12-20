"""Audition Ukrainian Qwen styles using a locally synthesized reference."""
import argparse
import os
from pathlib import Path
import subprocess
import time

REVISION = "117473bc495a17cde8d3198804d28dfa8a57d4a7"
REFERENCE = "Привіт! Я на зв’язку. Збірка готова, можемо продовжувати роботу. Цього разу навіть без сюрпризів."
PHRASE = "Привіт! Я на зв’язку. Збірка готова, можемо продовжувати роботу."


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", type=Path, required=True)
    parser.add_argument("--project", type=Path, required=True)
    parser.add_argument("--offline", action="store_true")
    parser.add_argument("--styles", nargs="+", choices=["neutral", "happy", "slightly-happy", "sad"],
                        default=["neutral", "happy", "slightly-happy", "sad"])
    args = parser.parse_args()
    root = args.data.resolve()
    os.environ["HF_HOME"] = str(root / "hf-cache")
    os.environ["TORCH_HOME"] = str(root / "torch-cache")
    os.environ["XDG_CACHE_HOME"] = str(root / "cache")
    os.environ["CUDA_CACHE_PATH"] = str(root / "cuda-cache")
    if args.offline:
        os.environ["HF_HUB_OFFLINE"] = "1"
        os.environ["TRANSFORMERS_OFFLINE"] = "1"
    output = root / "voice-test-output" / "qwen-uk"
    output.mkdir(parents=True, exist_ok=True)
    ref = output / "synthetic-reference.wav"
    if not ref.exists():
        python = root / "piper-voice-runtime" / "Scripts" / "python.exe"
        model = root / "piper-voices" / "uk_UA-oleksa-high" / "uk_UA-oleksa-high.onnx"
        result = subprocess.run(
            [str(python), "-B", str(args.project / "scripts" / "synthesize-piper.py"),
             str(model), "uk-UA", "1.0", "-1"], input=REFERENCE.encode(),
            capture_output=True, timeout=30, check=True,
        )
        if result.stdout[:4] != b"RIFF":
            raise RuntimeError("Invalid reference WAV")
        ref.write_bytes(result.stdout)

    import torch
    import soundfile as sf
    from huggingface_hub import snapshot_download
    from qwen_tts import Qwen3TTSModel

    local = snapshot_download("aloudreader/qwen3-tts-0.6b-uk-styles", revision=REVISION,
                              allow_patterns=["*.json", "*.safetensors", "*.txt"])
    tts = Qwen3TTSModel.from_pretrained(local, device_map="cuda:0", dtype=torch.bfloat16,
                                        attn_implementation="sdpa")
    prompt = tts.create_voice_clone_prompt(ref_audio=str(ref), ref_text=REFERENCE)
    generate = tts.model.generate

    for label, style in (("neutral", None), ("happy", "happy"),
                         ("slightly-happy", "slightly happy"), ("sad", "sad")):
        if label not in args.styles:
            continue
        def styled_generate(*a, **kw):
            if style:
                inputs = kw.get("input_ids")
                if inputs is None:
                    inputs = a[0]
                ids = tts._tokenize_texts([f"<|im_start|>user\n{style}<|im_end|>\n"])[0]
                kw["instruct_ids"] = [ids] * len(inputs)
            return generate(*a, **kw)

        start = time.monotonic()
        tts.model.generate = styled_generate
        try:
            wavs, rate = tts.generate_voice_clone(text=PHRASE, language="russian",
                voice_clone_prompt=prompt, non_streaming_mode=True)
        finally:
            tts.model.generate = generate
        sf.write(output / f"{label}.wav", wavs[0], rate)
        print(f"{label}: {time.monotonic() - start:.1f}s", flush=True)
    print("Auditions:", output)


if __name__ == "__main__":
    main()
