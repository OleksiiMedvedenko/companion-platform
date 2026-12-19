"""Compile a non-deployable C++ object and inventory pinned radio archives, offline.
No SDK edits, build/upload commands, serial, radio, partition or security changes.
"""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import tempfile

PROJECT = Path(__file__).resolve().parents[2]
DEFAULT = PROJECT.parent.parent / "ArduinoCLI"
TARGETS = re.compile(r"\b(?:esp_phy_(?:load_cal_and_init|load_cal_data_from_nvs|store_cal_data_to_nvs|erase_cal_data_in_nvs)|"
                     r"nvs_(?:flash_init(?:_partition)?|open(?:_from_partition)?|set_blob|set_u8|set_u32|set_str|commit|erase_all|erase_key)|"
                     r"esp_partition_(?:write(?:_raw)?|erase_range)|esp_flash_(?:write|erase_region)|spi_flash_(?:write|erase_range))\b")


def run(tool, *args):
    return subprocess.check_output([str(tool), *map(str, args)], text=True, errors="replace", stderr=subprocess.STDOUT)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main(root):
    tools = root / "data/packages/esp32/tools"
    sdk = tools / "esp32s3-libs/4.0.0"
    config = sdk / "dio_qspi/include/sdkconfig.h"
    if not config.is_file():
        raise ValueError("Pinned ESP32-S3 DIO/QSPI SDK not found")
    print("RADIO STATIC REVIEW ONLY - NO USB / NO FLASH")
    print(f"SDK config SHA256={sha(config)}")
    for line in config.read_text(encoding="utf-8", errors="replace").splitlines():
        if re.match(r"^#define CONFIG_(?:ESP_PHY_CALIBRATION_AND_DATA_STORAGE|ESP_WIFI_NVS_ENABLED|MBEDTLS_HAVE_TIME(?:_DATE)?|ESP_PHY_INIT_DATA_IN_PARTITION)\b", line):
            print(line)
    if "CONFIG_MBEDTLS_HAVE_TIME_DATE" not in config.read_text(encoding="utf-8", errors="replace"):
        print("CONFIG_MBEDTLS_HAVE_TIME_DATE absent in selected sdkconfig header; verify effective X.509 validation in pinned library.")
    candidates = sorted(p for p in tools.rglob("xtensa*-g++.exe") if p.parent.name == "bin" and p.name in
                        ("xtensa-esp-elf-g++.exe", "xtensa-esp32s3-elf-g++.exe"))
    gcc = next((p for p in candidates if "15.2.0_20251204" in run(p, "--version").splitlines()[0]), None)
    if gcc is None:
        raise ValueError("Pinned Xtensa cross-compiler 15.2.0_20251204 not found")
    print(run(gcc, "--version").splitlines()[0])
    toolprefix = gcc.name.replace("g++.exe", "")
    nm, objdump = (gcc.with_name(toolprefix + name + ".exe") for name in ("nm", "objdump"))
    scratch = PROJECT.parent / "KoKo-Temp"
    scratch.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="h23-object-", dir=scratch) as temp:
        obj = Path(temp) / "device-wire.o"
        run(gcc, "-std=gnu++17", "-Os", "-Wall", "-Wextra", "-Werror", "-c",
            PROJECT / "firmware/tests/device_wire_compile.cpp", "-o", obj)
        print(f"PASS Xtensa C++ object {obj.stat().st_size} bytes (not a firmware build/image)")
    report = scratch / "H23-radio-static-review.txt"
    lines = ["OFFLINE STATIC REVIEW ONLY. No hardware/network/security changes.", f"SDK config SHA256={sha(config)}"]
    lib_names = ("libesp_phy.a", "libnvs_flash.a", "libesp_wifi.a", "libesp_partition.a", "libspi_flash.a", "libesp-tls.a", "libmbedx509.a")
    for name in lib_names:
        # Prefer precisely matching DIO/QSPI or common ESP32-S3 libraries; no S31.
        paths = [sdk / "dio_qspi/lib" / name, sdk / "lib" / name]
        lib = next((p for p in paths if p.is_file()), None)
        if lib is None:
            print(name + ": not found in selected lib directories")
            continue
        label = f"{lib.relative_to(sdk)} SHA256={sha(lib)}"
        lines.append(label); print(label)
        symbols = run(nm, "-A", str(lib)).splitlines()
        selected = [line for line in symbols if TARGETS.search(line)]
        if name == "libmbedx509.a":
            selected += [line for line in symbols if "mbedtls_x509_time_is_" in line]
        lines.extend(selected)
        if name == "libesp_phy.a":
            for line in selected[:28]:
                print("  " + line.split(str(lib))[-1].strip())
            # Keep raw relocations and containing functions for PHY write calls.
            # A same-object reference can bypass --wrap; no safety claim from symbols.
            details = run(objdump, "-dr", str(lib)).splitlines()
            member = function = ""
            for line in details:
                if "file format" in line: member = line.strip()
                if re.match(r"^[0-9a-fA-F]+ <[^>]+>:$", line): function = line.strip()
                if "R_XTENSA" in line and TARGETS.search(line):
                    lines.append(f"{member} | {function} | {line.strip()}")
    for header in sorted(sdk.rglob("esp_config.h")):
        if "mbedtls" not in str(header).lower(): continue
        lines.append(f"{header.relative_to(sdk)} SHA256={sha(header)}")
        source = header.read_text(encoding="utf-8", errors="replace").splitlines()
        for i, line in enumerate(source):
            if "MBEDTLS_HAVE_TIME_DATE" in line:
                lines.extend(source[max(0,i-2):i+3])
    report.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Static report: {report}")
    print("PASS object compilation and available-symbol inventory; radio/PHY NVS safety and TLS date validation NOT established.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=DEFAULT)
    main(parser.parse_args().arduino.resolve())
