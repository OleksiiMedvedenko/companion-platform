"""Run portable H2 regression with host GCC, no SDK, USB or network access."""
import argparse
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
FW=ROOT/"firmware"
PORTABLE=("stable_lifecycle_test", "retry_schedule_test", "device_pump_test", "device_client_test",
          "session_window_test", "display_window_test", "provision_packet_test", "certificate_time_test",
          "radio_station_test", "network_diagnostics_test", "websocket_frames_test", "websocket_upgrade_test")


def run(*args):
    subprocess.run([str(x) for x in args],cwd=ROOT,check=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx",default="g++")
    args=parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="companion-h29-native-") as temp:
        stage=Path(temp)
        provision=runpy.run_path(str(ROOT/"scripts/provision-h2-trial.py"))["packet"]
        fixture=stage/"synthetic-packet.bin"
        fixture.write_bytes(provision("11111111-2222-4333-8444-555555555555",
            "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee","192.168.1.45","a"*64,"test-net","testpass",b"abc",1760000000000))
        flags=[args.cxx,"-std=c++17","-Wall","-Wextra","-Werror","-pedantic","-fsanitize=undefined",
               "-fno-sanitize-recover=all","-I",FW]
        for name in PORTABLE:
            exe=stage/name
            run(*flags,FW/"tests"/(name+".cpp"),"-o",exe)
            if name=="provision_packet_test":run(exe,fixture)
            else:run(exe)
        worker=stage/"network_worker_test"
        run(*flags,"-I",FW/"tests/mocks/network","-I",FW/"tests/mocks",
            FW/"tests/network_worker_test.cpp","-o",worker)
        for scenario in range(4):run(worker,scenario)
        for name in ("test_h29_image_plan","test_h29_deployment","test_h28_deployment","test_h27_deployment","test_h27_paced_provision"):
            run(sys.executable,"-B",FW/"tests"/(name+".py"))
    print("PASS H29 native regression: 12 portable executables, 4 worker scenarios, 46 Python tests. No device I/O.")


if __name__=="__main__":
    try: main()
    except (OSError,ValueError,subprocess.CalledProcessError) as error:
        raise SystemExit(f"STOP: {error}") from None
