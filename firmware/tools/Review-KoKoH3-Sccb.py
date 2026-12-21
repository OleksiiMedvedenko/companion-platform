"""Check direct SCCB bus lifecycle calls in the pinned camera archive."""

import argparse
import importlib.util
import json
from pathlib import Path
import subprocess

SPEC = importlib.util.spec_from_file_location("h3_init", Path(__file__).with_name("Review-KoKoH3-Init.py"))
review = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(review)

EXPECTED = {
    "SCCB_Init": {"i2c_new_master_bus"},
    "SCCB_Use_Port": {"SCCB_Deinit"},
    "SCCB_Deinit": {"i2c_master_get_bus_handle", "i2c_master_bus_rm_device", "i2c_del_master_bus"},
}


def lifecycle_calls(graph: dict[str, set[str]]) -> dict[str, list[str]]:
    result = {}
    for function, expected in EXPECTED.items():
        calls = {call for call in graph.get(function, ()) if "i2c_" in call or call.startswith("SCCB_")}
        if calls != expected:
            raise ValueError(f"SCCB lifecycle changed or missing: {function}")
        result[function] = sorted(calls)
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=review.inventory.DEFAULT)
    args = parser.parse_args()
    arduino = args.arduino.resolve()
    if not review.inventory.inspect(arduino)["passed"]:
        raise RuntimeError("SDK inventory changed; review before inspecting")
    objdump = arduino / "data/packages/esp32/tools/esp-x32/2512/bin/xtensa-esp32s3-elf-objdump.exe"
    archive = arduino / review.inventory.SDK / "lib/libespressif__esp32-camera.a"
    output = subprocess.check_output([str(objdump), "-dr", str(archive)], text=True, errors="replace")
    print(json.dumps({"scope": "direct relocations only", "calls": lifecycle_calls(review.call_graph(output))}, indent=2))
    print("A borrowed port may reach bus deletion. Runtime ownership and branch behavior remain unverified.")


if __name__ == "__main__":
    main()
