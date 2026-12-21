"""Test the static H3 review helpers without the SDK or hardware."""

import importlib.util
from pathlib import Path
import unittest

TOOLS = Path(__file__).resolve().parents[1] / "tools"


def load(name):
    spec = importlib.util.spec_from_file_location(name, TOOLS / (name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


compile_probe = load("Compile-KoKoH3-Probe")
review = load("Review-KoKoH3-Init")


class LinkReviewTests(unittest.TestCase):
    def test_only_direct_call_relocations_are_followed(self):
        graph = review.call_graph("""
00000000 <root>:
  0: R_XTENSA_ASM_EXPAND child
  1: R_XTENSA_SLOT0_OP .literal.root
Disassembly of section .data:
  2: R_XTENSA_ASM_EXPAND unrelated
00000000 <child>:
  0: R_XTENSA_ASM_EXPAND root
  1: R_XTENSA_ASM_EXPAND external
""")
        self.assertEqual(review.reachable_calls(graph, ("root",)), {"root", "child", "external"})

    def test_elf_target_validation(self):
        data = bytearray(20)
        data[:6] = b"\x7fELF\x01\x01"
        data[16:18] = (1).to_bytes(2, "little")
        data[18:20] = (94).to_bytes(2, "little")
        self.assertTrue(compile_probe.validate_xtensa_object(data))
        data[5] = 2
        self.assertFalse(compile_probe.validate_xtensa_object(data))
        self.assertFalse(compile_probe.validate_xtensa_object(b""))


if __name__ == "__main__":
    unittest.main()
