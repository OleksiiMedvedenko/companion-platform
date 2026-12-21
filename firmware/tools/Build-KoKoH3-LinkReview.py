"""Build an inert H3 link review on D:. Never upload or retain an app image."""

import argparse
import hashlib
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("h2_build", Path(__file__).with_name("Build-KoKoH2-LinkReview.py"))
base = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(base)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=ROOT.parent.parent / "ArduinoCLI")
    parser.add_argument("--scratch", type=Path, default=ROOT.parent / "KoKo-Temp")
    args = parser.parse_args()
    arduino, scratch = args.arduino.resolve(), args.scratch.resolve()
    if os.name != "nt" or scratch.drive.upper() != "D:":
        raise RuntimeError("Run on the existing Windows D: installation")
    if any(char.isspace() for char in str(arduino) + str(scratch)):
        raise RuntimeError("Arduino Windows recipes require space-free tool and scratch paths. "
                           "Supply existing D: paths with --arduino and --scratch. No settings were changed.")
    sdk = arduino / "data/packages/esp32/tools/esp32s3-libs/4.0.0"
    for path, digest in {
        sdk / "dio_qspi/include/sdkconfig.h": base.SDK_HASH,
        arduino / "sketchbook/libraries/M5GFX/src/lgfx/v1/platforms/esp32/common.inl":
            "f366ff4c563a345ed16e11b1e4665cbf4d1fda f563b0a1e487f97dca48c2860a".replace(" ", ""),
    }.items():
        if base.read_hash(path) != digest:
            raise RuntimeError("Toolchain changed: " + str(path))
    # Camera archive identity is checked by the existing SDK inventory.
    spec = importlib.util.spec_from_file_location("inventory", ROOT / "firmware/tools/Inspect-KoKoH3-Sdk.py")
    inventory = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(inventory)
    if not inventory.inspect(arduino)["passed"]:
        raise RuntimeError("Camera SDK inventory changed")
    scratch.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="h3-link-", dir=scratch) as temporary:
        stage = Path(temporary)
        sketch = stage / "KoKoH3LinkReview"
        source = sketch / "src"
        source.mkdir(parents=True)
        (sketch / "KoKoH3LinkReview.ino").write_text(
            "void setup() {}\nvoid loop() {}\n", encoding="utf-8")
        shutil.copyfile(ROOT / "firmware/KoKoH1/partitions.csv", sketch / "partitions.csv")
        for path in (ROOT / "firmware/h3-review").iterdir():
            if path.suffix in (".hpp", ".cpp"):
                shutil.copyfile(path, source / path.name)
        shutil.copyfile(ROOT / "firmware/radio-review/RadioFlashGuard.cpp", source / "RadioFlashGuard.cpp")
        env = dict(os.environ, TEMP=temporary, TMP=temporary,
                   ARDUINO_DIRECTORIES_DATA=str(arduino / "data"),
                   ARDUINO_DIRECTORIES_DOWNLOADS=str(arduino / "downloads"),
                   ARDUINO_DIRECTORIES_USER=str(arduino / "sketchbook"),
                   ARDUINO_BUILD_CACHE_PATH=str(stage / "cache"))
        cli = [str(arduino / "arduino-cli.exe"), "--config-file", str(arduino / "koko-arduino-cli.yaml")]
        flags = " ".join([f"-Wl,--wrap={name} -Wl,--undefined=__wrap_{name}" for name in base.WRAPS] +
                         ["-Wl,--undefined=koko_h3_peripheral_probe", "-Wl,--undefined=koko_h3_head_probe"])
        build = stage / "build"
        subprocess.run(cli + ["compile", "--clean", "--fqbn", base.FQBN, "--build-property",
                              "compiler.c.elf.extra_flags=" + flags, "--build-path", str(build), str(sketch)],
                       env=env, check=True)
        elf = build / "KoKoH3LinkReview.ino.elf"
        if not elf.is_file():
            raise RuntimeError("Missing linked ELF")
        gcc = base.find_gcc(arduino / "data/packages/esp32/tools")
        nm = gcc.with_name(gcc.name.replace("g++.exe", "nm.exe"))
        symbols = base.run([nm, "-g", "--defined-only", elf])
        for name in ("koko_h3_peripheral_probe", "koko_h3_head_probe", "esp_camera_init",
                     "esp_camera_deinit", "esp_camera_fb_get", "esp_camera_fb_return"):
            if not any(line.split()[-1:] == [name] for line in symbols.splitlines()):
                raise RuntimeError("Missing linked symbol: " + name)
        report = ("H3 inert link review\nFQBN: " + base.FQBN + "\nELF SHA256: " +
                  hashlib.sha256(elf.read_bytes()).hexdigest() + "\nFlags: " + flags +
                  "\nLinked adapter and camera symbols verified.\n" +
                  "Flash isolation and runtime behavior remain unverified. No image retained.\n")
        (scratch / "H3-link-review.txt").write_text(report, encoding="utf-8")
    print("PASS H3 inert link review; temporary build removed. No upload performed.")


if __name__ == "__main__":
    main()
