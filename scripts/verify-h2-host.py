"""Compile and execute the offline .NET probe. No Host process, LAN or USB."""
import json
from datetime import datetime
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    scratch = ROOT.parent / "KoKo-Temp"
    scratch.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="h21-probe-", dir=scratch) as artifacts:
        subprocess.run(["dotnet", "build", str(ROOT / "tests/DeviceProbe/DeviceProbe.csproj"),
                        "-c", "Release", "--artifacts-path", artifacts, "--disable-build-servers"],
                       cwd=ROOT, check=True)
        dll = Path(artifacts) / "bin/DeviceProbe/release/DeviceProbe.dll"
        output = subprocess.run(["dotnet", str(dll)], cwd=ROOT, check=True,
                                capture_output=True, text=True).stdout.splitlines()
        actual = json.loads(output[0])
        expected = json.loads((ROOT / "contracts/device/v1/display.example.json").read_text(encoding="utf-8"))[0]
        for frame in (expected, actual):
            value = frame["command"]["issuedAt"]
            frame["command"]["issuedAt"] = datetime.fromisoformat(value).isoformat()
        if actual != expected:
            raise ValueError("Host probe differs from shared fixture")
        if output[1:] != ["PASS host candidate (10 assertions)"]:
            raise ValueError("Unexpected probe output")
        print(output[1] + "; serialized fixture equal")


if __name__ == "__main__":
    main()
