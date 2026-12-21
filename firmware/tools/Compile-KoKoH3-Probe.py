"""Cross-compile H3 interfaces, optionally partially link the camera archive."""

import argparse
import hashlib
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CAMERA_ROOTS = ("esp_camera_init", "esp_camera_deinit", "esp_camera_fb_get", "esp_camera_fb_return")
SPEC = importlib.util.spec_from_file_location(
    "h3_inventory", Path(__file__).with_name("Inspect-KoKoH3-Sdk.py")
)
inventory = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(inventory)


def validate_xtensa_object(data: bytes) -> bool:
    # ELF32, little endian, relocatable, Xtensa (EM_XTENSA = 94).
    return (len(data) >= 20 and data[:6] == b"\x7fELF\x01\x01" and
            int.from_bytes(data[16:18], "little") == 1 and
            int.from_bytes(data[18:20], "little") == 94)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=inventory.DEFAULT)
    parser.add_argument("--scratch", type=Path, default=ROOT.parent / "KoKo-Temp")
    parser.add_argument("--link-only", action="store_true", help="Partially link the camera archive without a firmware image")
    args = parser.parse_args()
    arduino, scratch = args.arduino.resolve(), args.scratch.resolve()
    if os.name != "nt" or scratch.drive.upper() != "D:":
        raise RuntimeError("Run on the Windows D: development installation")
    if not inventory.inspect(arduino)["passed"]:
        raise RuntimeError("SDK inventory changed; review before compiling")
    sdk = arduino / inventory.SDK
    compiler = arduino / "data/packages/esp32/tools/esp-x32/2512/bin/xtensa-esp32s3-elf-g++.exe"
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
        object_data = output.read_bytes()
        if not validate_xtensa_object(object_data):
            raise RuntimeError("Expected little-endian ELF32 Xtensa relocatable object")
        print("PASS ESP32-S3 Xtensa object compile; SHA256=" + hashlib.sha256(object_data).hexdigest())
        test = [str(compiler), "-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-c",
                str(ROOT / "firmware/tests/h3_head_sample_test.cpp"), "-o", str(Path(temporary) / "test.o")]
        subprocess.run(test, check=True, env=dict(os.environ, TEMP=temporary, TMP=temporary))
        bus_test = [str(compiler), "-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-c",
                    str(ROOT / "firmware/tests/h3_shared_bus_test.cpp"), "-o", str(Path(temporary) / "bus-test.o")]
        subprocess.run(bus_test, check=True, env=dict(os.environ, TEMP=temporary, TMP=temporary))
        camera_test = [str(compiler), "-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-c",
                       str(ROOT / "firmware/tests/h3_camera_session_test.cpp"), "-o", str(Path(temporary) / "camera-test.o")]
        subprocess.run(camera_test, check=True, env=dict(os.environ, TEMP=temporary, TMP=temporary))
        print("PASS target compilation of exhaustive constexpr and boundary assertions")
        print("PASS target compilation of shared bus gate tests")
        print("PASS target compilation of camera session tests")
        if args.link_only:
            linker = compiler.with_name("xtensa-esp32s3-elf-ld.exe")
            nm = compiler.with_name("xtensa-esp32s3-elf-nm.exe")
            partial = Path(temporary) / "camera-partial.o"
            archive = sdk / "lib/libespressif__esp32-camera.a"
            subprocess.run([str(linker), "-EL", "-r", "--gc-sections", "-o", str(partial), str(output),
                            *[arg for root in CAMERA_ROOTS for arg in ("-u", root)], str(archive)],
                           check=True, env=dict(os.environ, TEMP=temporary, TMP=temporary))
            symbols = subprocess.check_output([str(nm), "-g", str(partial)], text=True)
            defined = {line.split()[-1] for line in symbols.splitlines()
                       if len(line.split()) >= 3 and line.split()[-2] in ("T", "W")}
            if not set(CAMERA_ROOTS) <= defined:
                raise RuntimeError("Camera API symbols missing from partial link")
            unresolved = sorted({line.split()[-1] for line in symbols.splitlines()
                                 if len(line.split()) == 2 and line.split()[0] == "U"})
            sensitive = [name for name in unresolved if any(
                term in name.lower() for term in ("nvs_", "flash_", "gpio", "ledc", "i2c", "dma", "heap", "malloc"))]
            print(f"PASS camera partial link: {len(CAMERA_ROOTS)} API symbols defined, {len(unresolved)} unresolved")
            print("Initialization-related unresolved symbols: " + ", ".join(sensitive))
    print("Temporary objects removed. No firmware image, device access or upload performed.")


if __name__ == "__main__":
    main()
