"""Check direct SCCB bus lifecycle calls in the pinned camera archive."""

import argparse
import importlib.util
import json
from pathlib import Path
import re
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


def ownership_evidence(disassembly: str, relocations: str) -> bool:
    # Check the pinned binary for the flag reference and a conditional read
    # before the deletion call. This is a structural check, not a control-flow proof.
    literal = re.search(r"RELOCATION RECORDS FOR \[\.literal\.SCCB_Deinit\]:\s*\n(.*?)(?:\n\s*\n|\Z)", relocations, re.S)
    body = re.search(r"^[0-9a-fA-F]+ <SCCB_Deinit>:\s*\n(.*?)(?=\nDisassembly of section |\n[0-9a-fA-F]+ <|\Z)", disassembly, re.M | re.S)
    if not literal or not body or not re.search(r"00000010\s+R_XTENSA_32\s+\.bss\.sccb_owns_i2c_port\b", literal[1]):
        return False
    return bool(re.search(r"literal\.SCCB_Deinit\+0x10.*?\bl8ui\b.*?\bbeqz\b.*?R_XTENSA_ASM_EXPAND\s+i2c_del_master_bus\b", body[1], re.S))


def frame_bus_calls(graph: dict[str, set[str]]) -> list[str]:
    roots = ("esp_camera_fb_get", "esp_camera_fb_return")
    if not all(root in graph for root in roots):
        raise ValueError("Frame entry points missing")
    calls = review.reachable_calls(graph, roots)
    return sorted(name for name in calls if "sccb" in name.lower() or "i2c" in name.lower())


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
    relocations = subprocess.check_output([str(objdump), "-r", str(archive)], text=True, errors="replace")
    guarded = ownership_evidence(output, relocations)
    if not guarded:
        raise RuntimeError("Ownership guard evidence changed; inspect the pinned binary")
    graph = review.call_graph(output)
    frame_calls = frame_bus_calls(graph)
    if frame_calls:
        raise RuntimeError("Frame path has direct bus calls; review capture serialization")
    print(json.dumps({"scope": "direct relocations and structural guard check", "calls": lifecycle_calls(graph), "ownership_guard_evidence": guarded, "frame_bus_calls": frame_calls}, indent=2))
    print("Ownership flag guards deletion in the inspected path. Runtime behavior and serialization remain unverified.")


if __name__ == "__main__":
    main()
