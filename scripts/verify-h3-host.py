"""End-to-end check of the Host capability contract with a simulated robot.
Loopback only. No physical device, LAN listener, real credentials, OS trust store or flash.
Build output and throwaway identities stay in KoKo-Temp and are removed.
"""
import hashlib
from pathlib import Path
import shutil
import signal
import socket
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
CONTRACT = ROOT / "contracts/device/v2-capabilities"
PREFIX = "companion-simulator-"
# The same private operator file and request path that Studio uses.
BRIDGE = """
import { pathToFileURL } from "node:url";
const { loadOperator, requestOperator } = await import(pathToFileURL(process.argv[1]).href);
const reply = await requestOperator(loadOperator(process.argv[2]), "status");
if (reply.status !== 200 || typeof reply.body.status.connected !== "boolean") process.exit(1);
"""


def check_revision():
    expected, *entries = (CONTRACT / "REVISION.sha256").read_text(encoding="ascii").splitlines()
    actual = [f"{hashlib.sha256((CONTRACT / line.split()[1]).read_bytes()).hexdigest()}  {line.split()[1]}" for line in entries]
    if entries != actual or hashlib.sha256(("\n".join(actual) + "\n").encode("ascii")).hexdigest() != expected:
        raise ValueError("Candidate revision drift")
    source = (ROOT / "src/Companion.Host/Device/GatewaySettings.cs").read_text(encoding="utf-8")
    if f'CapabilityWireRevision = "{expected}"' not in source:
        raise ValueError("Host does not pin the current candidate revision")
    return expected


def is_free(port):
    with socket.socket() as probe:
        return probe.connect_ex(("127.0.0.1", port)) != 0


def run_folders(scratch):
    return set(scratch.glob(PREFIX + "*"))


def wait_until(condition, name, seconds=30):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        value = condition()
        if value:
            return value
        time.sleep(0.2)
    raise ValueError(name)


def verify_demo(dll, scratch):
    """Start the owner's command on the default ports, use Studio's client, then press Ctrl+Break."""
    before = run_folders(scratch)
    demo = subprocess.Popen(["dotnet", str(dll), "--no-studio"], cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
    try:
        folder = wait_until(lambda: next(iter(run_folders(scratch) - before), None), "No run folder")
        wait_until(lambda: not is_free(5080), "Demo Host did not start")
        if shutil.which("node"):
            subprocess.run(["node", "--input-type=module", "-e", BRIDGE, str(ROOT / "src/Companion.Web/server/physicalDevice.mjs"),
                            str(folder / "operator.json")], cwd=ROOT, check=True, timeout=15)
            print("PASS Studio operator client reads the simulated Host", flush=True)
        else:
            print("NOT RUN: Studio client check needs node")
        demo.send_signal(signal.CTRL_BREAK_EVENT)
        output, _ = demo.communicate(timeout=20)
    finally:
        if demo.poll() is None:
            demo.kill()
    if demo.returncode != 0 or "SIMULATED ROBOT" not in output:
        raise ValueError(f"Demo exit {demo.returncode}: {output}")
    wait_until(lambda: is_free(5080) and is_free(5081), "Demo left a listener", 5)
    if folder.exists():
        raise ValueError("Demo left its run folder")
    print("PASS demo start and stop on ports 5080 and 5081, nothing left behind", flush=True)


def main():
    revision = check_revision()
    scratch = ROOT.parent / "KoKo-Temp"
    scratch.mkdir(exist_ok=True)
    before = run_folders(scratch)
    with tempfile.TemporaryDirectory(prefix="h3-host-", dir=scratch) as artifacts:
        for project in ("DeviceGatewayProbe", "DeviceSimulator"):
            subprocess.run(["dotnet", "build", str(ROOT / f"tests/{project}/{project}.csproj"), "-c", "Release",
                            "--artifacts-path", artifacts, "--disable-build-servers"], cwd=ROOT, check=True)
        binaries = Path(artifacts) / "bin"
        subprocess.run(["dotnet", str(binaries / "DeviceGatewayProbe/release/DeviceGatewayProbe.dll"), "--capabilities"],
                       cwd=ROOT, check=True, timeout=150)
        simulator = binaries / "DeviceSimulator/release/DeviceSimulator.dll"
        subprocess.run(["dotnet", str(simulator), "--check"], cwd=ROOT, check=True, timeout=150)
        if is_free(5080) and is_free(5081):
            verify_demo(simulator, scratch)
        else:
            print("NOT RUN: demo on 5080 and 5081, the ports are in use. Ephemeral ports were checked.")
    if run_folders(scratch) - before:
        raise ValueError("A run folder was left behind")
    print(f"PASS H3 Host with simulated robot, candidate {revision[:12]} (not frozen)")


if __name__ == "__main__":
    main()
