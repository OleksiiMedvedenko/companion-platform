"""Build and run firmware C++ tests on this PC with g++ or installed MSVC. No device I/O."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "firmware/tests"
SCRATCH = ROOT.parent / "KoKo-Temp"
INCLUDES = {"network_worker_test": ("mocks/network", "mocks"), "confirm_test": ("mocks",)}
SCENARIOS = {"network_worker_test": range(4), "confirm_test": range(21)}
VARIANTS = {"expression_client_test": ("KOKO_EXPRESSION_PREVIEW=0", "KOKO_EXPRESSION_PREVIEW=1")}


def msvc_environment():
    """Environment of the newest Visual Studio x64 tools, without changing the system."""
    base = Path(os.environ.get("ProgramFiles(x86)", "")) / "Microsoft Visual Studio/Installer"
    if not (base / "vswhere.exe").is_file():
        return None
    path = subprocess.check_output([base / "vswhere.exe", "-latest", "-products", "*", "-requires",
                                    "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                    "-property", "installationPath"], text=True).strip()
    if not path:
        return None
    setup = Path(path) / "VC/Auxiliary/Build/vcvars64.bat"
    env = dict(os.environ, PATH=os.environ["PATH"] + os.pathsep + str(base))
    text = subprocess.check_output(f'cmd /d /s /c ""{setup}" >nul && set"', env=env, text=True, errors="replace")
    return dict(line.split("=", 1) for line in text.splitlines() if "=" in line[1:])


def provision_fixture(folder):
    """Synthetic values only, same packet as the H2.9 regression."""
    packet = runpy.run_path(str(ROOT / "scripts/provision-h2-trial.py"))["packet"]
    path = folder / "synthetic-packet.bin"
    path.write_bytes(packet("11111111-2222-4333-8444-555555555555", "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee",
                            "192.168.1.45", "a" * 64, "test-net", "testpass", b"abc", 1760000000000))
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pattern", nargs="?", default="*_test")
    parser.add_argument("--cxx", default=shutil.which("g++"))
    args = parser.parse_args()
    env = None if args.cxx else msvc_environment()
    if not args.cxx and not env:
        raise SystemExit("STOP: neither g++ nor Visual Studio C++ tools were found")
    cl = None if args.cxx else shutil.which("cl", path=env.get("PATH") or env.get("Path"))
    print("Compiler:", args.cxx or cl)
    jobs = [(source, define) for source in sorted(TESTS.glob(args.pattern + ".cpp")) for define in VARIANTS.get(source.stem, (None,))]

    def check(job, folder):
        source, define = job
        folder.mkdir()
        output = folder / f"{source.stem}.exe"
        if args.cxx:
            command = [args.cxx, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic",
                       "-fsanitize=undefined", "-fno-sanitize-recover=all", "-pthread",
                       *(["-D" + define] if define else []), str(source), "-o", str(output)]
        else:
            # GCC checks own the strict warnings; MSVC adds AddressSanitizer.
            command = [cl, "/nologo", "/std:c++17", "/permissive-", "/Zc:__cplusplus", "/utf-8", "/W3",
                       "/EHsc", "/Zi", "/fsanitize=address", *(["/D" + define] if define else []),
                       str(source), "/Fe:" + str(output)]
        folders = [ROOT / "firmware", *(TESTS / name for name in INCLUDES.get(source.stem, ()))]
        command += [("-I" if args.cxx else "/I") + str(path) for path in folders]
        runs = [[str(output), str(value)] for value in SCENARIOS.get(source.stem, ())] or [[str(output)]]
        if source.stem == "provision_packet_test":
            runs = [[str(output), str(provision_fixture(folder))]]
        name = source.stem + (f" [{define}]" if define else "")
        for step in (command, *runs):
            result = subprocess.run(step, cwd=folder, env=env, text=True, errors="replace",
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
            if result.returncode:
                return False, f"FAIL {name} ({'build' if step is command else 'run'})\n{result.stdout[-3000:]}"
        return True, "PASS " + name

    passed, count = 0, len(jobs)
    with tempfile.TemporaryDirectory(prefix="native-", dir=SCRATCH if SCRATCH.is_dir() else None) as temp, \
            ThreadPoolExecutor(min(8, max(1, (os.cpu_count() or 2) // 2))) as pool:
        for ok, text in pool.map(check, jobs, [Path(temp) / str(i) for i in range(count)]):
            passed += ok
            print(text, flush=True)
    print(f"{passed}/{count} passed")
    raise SystemExit(passed != count or not count)


if __name__ == "__main__":
    main()
