"""Run expression and legacy DeviceClient tests with host GCC, no device I/O."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default="g++")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="companion-h212-native-") as temp:
        for enabled in (0, 1):
            output = Path(temp) / f"expression-{enabled}"
            subprocess.run([args.cxx, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic",
                            "-fsanitize=undefined", "-fno-sanitize-recover=all",
                            f"-DKOKO_EXPRESSION_PREVIEW={enabled}",
                            str(ROOT / "firmware/tests/expression_client_test.cpp"), "-o", str(output)],
                           cwd=ROOT, check=True)
            subprocess.run([str(output)], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
