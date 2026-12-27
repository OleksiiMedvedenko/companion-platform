"""Connect H29 to the local gateway using the existing private Windows pairing.
No flash writes, no credential prompts, no Host startup. Physical LCD grant required.
"""
import argparse
from pathlib import Path
import subprocess
import sys


def guide(port):
    import serial
    from companion_trial_guide import follow
    scratch=Path(__file__).resolve().parents[2]/"KoKo-Temp"
    dev=serial.Serial(port=None,baudrate=115200,timeout=0.3)
    dev.dtr=dev.rts=False  # opening must not reset the robot
    dev.port=port
    with open(scratch/"H3-guide.log","w",encoding="ascii",errors="replace") as log:
        dev.open()
        try:follow(dev,log,lambda text:print("\n>>> "+text,flush=True))
        finally:dev.close()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port",default="COM3")
    parser.add_argument("--private",type=Path,default=Path.home()/"KoKoBackup/H27-private")
    parser.add_argument("--revision",choices=("H29","H212","H213","H3"),default="H29")
    parser.add_argument("--guide",action="store_true",help="H3 trial: then show each next step until the robot is ready to be kept")
    args=parser.parse_args()
    if args.guide and args.revision!="H3":parser.error("--guide needs --revision H3")
    private=args.private.resolve()
    if not private.is_relative_to((Path.home()/"KoKoBackup").resolve()):
        raise SystemExit("STOP: pairing must remain in KoKoBackup outside Git")
    device=private/"device.json"
    wifi=private/"wifi.json"
    if not device.is_file() or not wifi.is_file():
        raise SystemExit("STOP: existing device.json and DPAPI wifi.json required in private pairing directory")
    subprocess.run([sys.executable,"-B",str(Path(__file__).with_name("provision-h2-trial.py")),
                    "--send","--revision",args.revision,"--config",str(device),"--wifi-profile",str(wifi),
                    "--port",args.port],check=True)
    if args.guide:guide(args.port)


if __name__=="__main__":
    try: main()
    except (OSError,ValueError,subprocess.CalledProcessError) as error:
        raise SystemExit(f"STOP: Companion provisioner did not complete ({type(error).__name__})") from None
