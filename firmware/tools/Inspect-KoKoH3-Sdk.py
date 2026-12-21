"""Read-only inventory of the existing H3 SDK. Never opens a device."""

import argparse
import hashlib
import json
from pathlib import Path

DEFAULT = Path(__file__).resolve().parents[4] / "ArduinoCLI"
SDK = Path("data/packages/esp32/tools/esp32s3-libs/4.0.0")
FILES = {
    "dio_qspi/include/sdkconfig.h": "999f8861717c780a2668ee8977fd96b63cd60c48c807b675dac7175620dad06d",
    "include/espressif__esp32-camera/driver/include/esp_camera.h": "2eceb4974dfc669d0fdc2d52ce737fe04bd6eb20bc2c34fd363d6ce86cf11771",
    "lib/libespressif__esp32-camera.a": "b0fd40728c2ab3d5ce6ee83615be1315addc0126f824ffd5e0cd11256fddbe1a",
}
CAMERA_API = ("esp_camera_init", "esp_camera_deinit", "esp_camera_fb_get", "esp_camera_fb_return")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def inspect(arduino: Path) -> dict:
    sdk = arduino / SDK
    checks = {}
    for relative, expected in FILES.items():
        path = sdk / relative
        actual = sha256(path) if path.is_file() else None
        checks[relative] = {"sha256": actual, "matches": actual == expected}
    header = sdk / "include/espressif__esp32-camera/driver/include/esp_camera.h"
    source = header.read_text(encoding="utf-8") if header.is_file() else ""
    symbols = {name: name in source for name in CAMERA_API}
    return {"scope": "local SDK files only", "files": checks, "camera_api": symbols,
            "passed": all(item["matches"] for item in checks.values()) and all(symbols.values())}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=DEFAULT)
    args = parser.parse_args()
    result = inspect(args.arduino.resolve())
    print(json.dumps(result, indent=2))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
