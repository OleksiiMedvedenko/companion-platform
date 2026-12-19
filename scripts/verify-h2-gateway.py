"""Build and exercise the real .NET gateway on two ephemeral loopback ports.
No physical device, LAN listener, credential storage, certificate trust store or flash.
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
    source = (ROOT / "src/Companion.Host/Device/GatewaySettings.cs").read_text(encoding="utf-8")
    if f'WireRevision = "{expected}"' not in source:
        raise ValueError("Gateway contract revision mismatch")
    scratch = ROOT.parent / "KoKo-Temp"
    scratch.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="h26-gateway-", dir=scratch) as artifacts:
        subprocess.run(["dotnet", "build", str(ROOT / "tests/DeviceGatewayProbe/DeviceGatewayProbe.csproj"),
                        "-c", "Release", "--artifacts-path", artifacts, "--disable-build-servers"], cwd=ROOT, check=True)
        dll = Path(artifacts) / "bin/DeviceGatewayProbe/release/DeviceGatewayProbe.dll"
        subprocess.run(["dotnet", str(dll)], cwd=ROOT, check=True, timeout=60)
    print(f"PASS H2.6 loopback gateway probe, revision {expected[:12]}")


if __name__ == "__main__":
    main()
