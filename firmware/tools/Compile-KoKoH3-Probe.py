"""Cross-compile the H3 interface probe to an object. No link or upload."""

import argparse
import hashlib
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "h3_inventory", Path(__file__).with_name("Inspect-KoKoH3-Sdk.py")
)
inventory = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(inventory)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=inventory.DEFAULT)
    parser.add_argument("--scratch", type=Path, default=ROOT.parent / "KoKo-Temp")
    args = parser.parse_args()
    arduino, scratch = args.arduino.resolve(), args.scratch.resolve()
    if os.name != "nt" or scratch.drive.upper() != "D:":
        raise RuntimeError("Run on the Windows D: development installation")
    if not inventory.inspect(arduino)["passed"]:
        raise RuntimeError("SDK inventory changed; review before compiling")
    sdk = arduino / inventory.SDK
    compiler = arduino / "data/packages/esp32/tools/esp-x32/2512/bin/xtensa-esp-elf-g++.exe"
    version = subprocess.check_output([str(compiler), "--version"], text=True).splitlines()[0]
    if "15.2.0_20251204" not in version:
        raise RuntimeError("Unexpected Xtensa compiler version")

    includes = [sdk / "dio_qspi/include"]
    components = ("esp_common", "esp_driver_i2c", "esp_driver_ledc", "esp_hal_gpio",
                  "esp_hal_i2c", "esp_hal_ledc", "esp_hal_rtc_timer", "esp_hw_support",
                  "esp_system", "freertos", "hal", "heap", "log", "soc", "xtensa",
                  "espressif__esp32-camera", "espressif__esp_jpeg")
    for component in components:
        folder = sdk / "include" / component
        if folder.is_dir():
            for path in sorted(folder.rglob("include")):
                includes.append(path)
                includes.extend(p for p in (path / "esp32s3", path / "soc/esp32s3") if p.is_dir())
            includes.extend(p for p in (folder / "esp32s3/include", folder / "port/xtensa/include",
                                        folder / "config/include") if p.is_dir())
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="h3-compile-", dir=scratch) as temporary:
        output = Path(temporary) / "interface.o"
        command = [str(compiler), "-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-DESP_PLATFORM",
                   "-DIDF_TARGET_ESP32S3", "-c", str(ROOT / "firmware/h3-review/InterfaceProbe.cpp"),
                   "-o", str(output)]
        command.extend("-I" + str(path) for path in dict.fromkeys(includes))
        result = subprocess.run(command, env=dict(os.environ, TEMP=temporary, TMP=temporary))
        if result.returncode:
            raise RuntimeError(f"Xtensa compilation failed ({result.returncode})")
        print("PASS Xtensa object compile; SHA256=" + hashlib.sha256(output.read_bytes()).hexdigest())
        test = [str(compiler), "-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-c",
                str(ROOT / "firmware/tests/h3_head_sample_test.cpp"), "-o", str(Path(temporary) / "test.o")]
        subprocess.run(test, check=True, env=dict(os.environ, TEMP=temporary, TMP=temporary))
        print("PASS target compilation of exhaustive constexpr and boundary assertions")
    print("Object removed. No linking, device access or upload performed.")


if __name__ == "__main__":
    main()
