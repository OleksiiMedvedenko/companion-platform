"""Compile/execute candidate inbound codec probe from the pinned monorepo SDK.
No network listeners, firmware changes or device access.
"""
import hashlib
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CONTRACT = ROOT / "contracts/device/v1"


def main():
    expected, *entries = (CONTRACT / "REVISION.sha256").read_text(encoding="ascii").splitlines()
    names = ["display.schema.json", "message.schema.json", "WIRE.md", "../../v1/reaction-command.schema.json"]
    actual = [f"{hashlib.sha256((CONTRACT / name).read_bytes()).hexdigest()}  {name}" for name in names]
    if entries != actual or hashlib.sha256(("\n".join(actual) + "\n").encode("ascii")).hexdigest() != expected:
        raise ValueError("Candidate revision drift")
    scratch = ROOT.parent / "KoKo-Temp"
    scratch.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="h21b-probe-", dir=scratch) as artifacts:
        subprocess.run(["dotnet", "build", str(ROOT / "tests/DeviceSessionProbe/DeviceSessionProbe.csproj"),
                        "-c", "Release", "--artifacts-path", artifacts, "--disable-build-servers"], cwd=ROOT, check=True)
        dll = Path(artifacts) / "bin/DeviceSessionProbe/release/DeviceSessionProbe.dll"
        subprocess.run(["dotnet", str(dll), str(CONTRACT)], cwd=ROOT, check=True)
    print(f"PASS candidate revision {expected[:12]}")


if __name__ == "__main__":
    main()
