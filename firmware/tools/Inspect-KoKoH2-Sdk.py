"""Read only: identify installed H2 API candidates and Wi-Fi/PHY storage flags.
No device access, SDK installs, credentials, config changes or compilation.
"""
import argparse
import hashlib
from pathlib import Path
import re
import os

PROJECT = Path(__file__).resolve().parents[2]
DEFAULT = PROJECT.parent.parent / "ArduinoCLI"
FLAGS = re.compile(r"^\s*(?:#define\s+)?CONFIG_(?:ESP_PHY_CALIBRATION_AND_DATA_STORAGE|ESP_WIFI_NVS_ENABLED|"
                   r"MBEDTLS_HAVE_TIME(?:_DATE)?|ESP_TLS_INSECURE|ESP_TLS_SKIP_SERVER_CERT_VERIFY)\b")
TARGETS = {
    "esp_wifi.h": r"esp_wifi_set_storage\(|WIFI_INIT_CONFIG_DEFAULT\(|esp_wifi_init\(",
    "esp_wifi_types.h": r"WIFI_STORAGE_RAM|WIFI_STORAGE_FLASH",
    "esp_phy_init.h": r"esp_phy_load_cal_data_from_nvs\(|esp_phy_store_cal_data_to_nvs\(|esp_phy_erase_cal_data_in_nvs\(",
    "esp_wifi_types_generic.h": r"WIFI_STORAGE_RAM|WIFI_STORAGE_FLASH",
    "esp_websocket_client.h": r"cert_pem;|skip_cert_common_name_check;|headers;|network_timeout_ms;|disable_auto_reconnect;",
    "esp_tls.h": r"cacert_buf;|skip_common_name;|common_name;",
    "esp_timer.h": r"^int64_t esp_timer_get_time\(",
    "NetworkClientSecure.h": r"setCACert\(|setHandshakeTimeout\(|setInsecure\(",
    "WiFiGeneric.cpp": r"\.nvs_enable\s*=|esp_wifi_set_storage\(|esp_wifi_init\(",
    "STA.cpp": r"esp_wifi_set_storage\(",
    "sdkconfig.h": FLAGS,
    "sdkconfig": FLAGS,
}


def inspect(root):
    packages = root / "data/packages/esp32"
    core = packages / "hardware/esp32/4.0.0"
    if not core.is_dir():
        print("H2 SDK inventory: pinned core not found; no changes made.")
        return
    tools = packages / "tools"
    # Arduino 4.x may package architecture-specific libraries directly under
    # esp32s3-libs/<version> rather than esp32-arduino-libs/<version>/esp32s3.
    sdk_roots = sorted(set(p for pattern in ("*/*/esp32s3", "*esp32s3*lib*/*", "*esp32s3*sdk*/*")
                           for p in tools.glob(pattern) if p.is_dir()))
    candidates = [p for p in (core / "libraries/NetworkClientSecure/src/NetworkClientSecure.h",
                              core / "libraries/WiFi/src/WiFiGeneric.cpp", core / "libraries/WiFi/src/STA.cpp") if p.is_file()]
    platform = core / "platform.txt"
    if platform.is_file():
        for line in platform.read_text(encoding="utf-8", errors="replace").splitlines():
            if re.search(r"^(?:compiler\.sdk\.path|compiler\.libs\.path|build\.sdk\.path)=", line):
                print("platform:", line[:240])
    if not sdk_roots:
        print("Checking library/SDK tool packages for alternate ESP32-S3 layout.")
        sdk_roots = sorted(p for p in tools.iterdir() if p.is_dir() and
                           ("lib" in p.name.lower() or "sdk" in p.name.lower())) if tools.is_dir() else []
    for sdk in sdk_roots:
        print("SDK candidate:", sdk.relative_to(root))
        for directory, dirs, names in os.walk(sdk):
            # Avoid walking SDK subtrees for other chip architectures.
            dirs[:] = [d for d in dirs if not re.fullmatch(r"esp32(?:c[0-9]+|h[0-9]+|p[0-9]+|s2)?", d)]
            candidates.extend(Path(directory) / name for name in names if name in TARGETS)
    if not sdk_roots: print("No SDK candidate paths found under tools; further inventory needed.")
    for name in TARGETS:
        matching = sorted(set(p for p in candidates if p.name == name))
        if not matching:
            print(f"{name}: not found in inspected paths")
            continue
        for path in matching:
            data = path.read_bytes()
            lines = data.decode("utf-8", errors="replace").splitlines()
            pattern = TARGETS[name]
            hits = [line.strip() for line in lines if re.search(pattern, line) and not line.lstrip().startswith(("*", "//"))]
            print(f"{path.relative_to(root)} SHA256={hashlib.sha256(data).hexdigest()[:16]}")
            for line in hits[:10]:
                print("  " + line[:180])
    print("SDK inventory only. Header/flag presence is not proof of safe networking or NVS isolation.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=DEFAULT)
    inspect(parser.parse_args().arduino.resolve())
