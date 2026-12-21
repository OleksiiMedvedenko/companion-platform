"""Inspect direct Xtensa call relocations in the pinned camera archive."""

import argparse
import importlib.util
import json
from pathlib import Path
import re
import subprocess

SPEC = importlib.util.spec_from_file_location(
    "h3_inventory", Path(__file__).with_name("Inspect-KoKoH3-Sdk.py")
)
inventory = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(inventory)
FUNCTION = re.compile(r"^[0-9a-fA-F]+ <([^>]+)>:$")
CALL = re.compile(r"R_XTENSA_ASM_EXPAND\s+([^\s+]+)")
ROOTS = ("esp_camera_init", "esp_camera_deinit")


def call_graph(disassembly: str) -> dict[str, set[str]]:
    graph: dict[str, set[str]] = {}
    current = None
    for line in disassembly.splitlines():
        if line.startswith("Disassembly of section "):
            current = None
        function = FUNCTION.match(line.strip())
        if function:
            current = function[1]
            graph.setdefault(current, set())
        call = CALL.search(line)
        if current and call:
            graph[current].add(call[1])
    return graph


def reachable_calls(graph: dict[str, set[str]], roots: tuple[str, ...]) -> set[str]:
    seen: set[str] = set()
    pending = list(roots)
    while pending:
        name = pending.pop()
        if name not in seen:
            seen.add(name)
            pending.extend(graph.get(name, ()))
    return seen


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino", type=Path, default=inventory.DEFAULT)
    args = parser.parse_args()
    arduino = args.arduino.resolve()
    if not inventory.inspect(arduino)["passed"]:
        raise RuntimeError("SDK inventory changed; review before inspecting")
    objdump = arduino / "data/packages/esp32/tools/esp-x32/2512/bin/xtensa-esp32s3-elf-objdump.exe"
    archive = arduino / inventory.SDK / "lib/libespressif__esp32-camera.a"
    output = subprocess.check_output([str(objdump), "-dr", str(archive)], text=True, errors="replace")
    graph = call_graph(output)
    if not all(root in graph for root in ROOTS):
        raise RuntimeError("Camera entry points missing from disassembly")
    reachable = reachable_calls(graph, ROOTS)
    effects = sorted(name for name in reachable if any(term in name.lower() for term in (
        "gpio", "sccb", "i2c", "ledc", "dma", "heap", "malloc", "calloc", "free", "nvs", "flash", "delay")))
    print(json.dumps({"scope": "direct ASM_EXPAND relocations only", "roots": ROOTS,
                      "reachable_symbols": len(reachable), "effect_related_symbols": effects}, indent=2))
    print("Indirect calls, ROM behavior and runtime branches require separate review.")


if __name__ == "__main__":
    main()
