"""One-shot volatile USB provisioner for a separately approved H27-H29, H212, H213 or H3 image.
Never flashes, sets eFuses, installs trust, starts Host or stores Wi-Fi data.
Use only after physical candidate approval/boot; do not send to H1/factory.
"""
import argparse
import binascii
import getpass
import ipaddress
import json
from pathlib import Path
import re
import struct
import subprocess
import time
import uuid

PRIVATE = tuple(ipaddress.ip_network(n) for n in ("10.0.0.0/8","172.16.0.0/12","192.168.0.0/16"))


def packet(device_id,boot_id,address,token,ssid,password,der,utc_ms):
    ip=ipaddress.IPv4Address(address)
    if not any(ip in net for net in PRIVATE) or not re.fullmatch(r"[a-f0-9]{64}",token):
        raise ValueError("Invalid private address or device credential")
    ssid=ssid.encode("utf-8")
    try:
        password=password.encode("ascii")
    except UnicodeEncodeError:
        raise ValueError("Wi-Fi passphrase must be printable ASCII; check keyboard layout") from None
    if not 1<=len(ssid)<=32 or b"\0" in ssid or not 8<=len(password)<=63 or any(not 32<=v<=126 for v in password):
        raise ValueError("Invalid WPA2 personal SSID/passphrase length or encoding")
    if not 1<=len(der)<=2048 or not 1735689601000<=utc_ms<=253402300796000:
        raise ValueError("Invalid DER or trusted UTC")
    d,b=uuid.UUID(device_id),uuid.UUID(boot_id)
    if d.int==0 or b.int==0:
        raise ValueError("Invalid device or boot identity")
    payload=struct.pack("<16s16s4sHQBBH64s",d.bytes,b.bytes,ip.packed,5081,utc_ms,
                        len(ssid),len(password),len(der),token.encode("ascii"))+ssid+password+der
    head=b"K27P"+struct.pack("<H",len(payload))+payload
    return head+struct.pack("<I",binascii.crc32(head))


# The private profile is created locally by Windows PowerShell with DPAPI
# (same Windows user and PC). Plaintext travels only in process memory/stdout
# captured by this process; never via command-line args, Git or persistent files.
_WIFI_READ = r"""
$ErrorActionPreference = 'Stop'
[Console]::InputEncoding = [System.Text.UTF8Encoding]::new($false)
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)
$p = Get-Content -LiteralPath ([Console]::ReadLine()) -Raw -Encoding UTF8 | ConvertFrom-Json
$s = ConvertTo-SecureString -String $p.passwordDpapi
try {
    $plain = [System.Net.NetworkCredential]::new('', $s).Password
    [Console]::Write((@{ssid = [string]$p.ssid; password = $plain} | ConvertTo-Json -Compress))
} finally { $plain = $null; $s.Dispose() }
"""


def load_wifi_profile(path):
    path = path.resolve()
    root = (Path.home() / "KoKoBackup").resolve()
    if not path.is_relative_to(root) or not path.is_file():
        raise ValueError("Wi-Fi profile must be an existing private file under KoKoBackup")
    try:
        result = subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", _WIFI_READ],
                                input=str(path)+"\n", encoding="utf-8", capture_output=True, timeout=15)
        if result.returncode:
            raise ValueError("DPAPI profile decryption failed")
        credentials = json.loads(result.stdout)
        if set(credentials) != {"ssid", "password"} or not all(isinstance(v, str) for v in credentials.values()):
            raise ValueError("Invalid Wi-Fi profile")
        return credentials["ssid"], credentials["password"]
    except (OSError, ValueError, TypeError, subprocess.TimeoutExpired):
        raise ValueError("Cannot read the private DPAPI Wi-Fi profile on this Windows account") from None


def send_paced(dev, data, monotonic=time.monotonic, sleep=time.sleep):
    # HW USB CDC can discard bytes when its RX queue fills. Keep each burst
    # below a USB packet, give the renderer time to drain its receive queue.
    # Stay inside the existing firmware's 2 s whole-frame deadline.
    began=monotonic()
    for offset in range(0,len(data),32):
        if monotonic()-began>=1.65:
            raise RuntimeError("USB transfer exceeded safe receive budget; do not resend")
        chunk=data[offset:offset+32]
        if dev.write(chunk)!=len(chunk):
            raise RuntimeError("Incomplete provision write")
        if offset+len(chunk)<len(data):
            sleep(0.025)
    if monotonic()-began>=1.65:
        raise RuntimeError("USB transfer exceeded safe receive budget; do not resend")


def wait_for_quiet(dev,revision,monotonic=time.monotonic):
    # On 2026-12-27 the robot got an incomplete packet. The likely cause is its
    # 2 s report on the same USB port. Send right after a report, not across one.
    end=monotonic()+5
    while monotonic()<end:
        if dev.readline(512).startswith(f"{revision} rail display ".encode()):return True
    return False


def send(config,port,revision="H27",wifi_profile=None):
    import serial
    # Preserve credentials outside Git. Only prompt locally; no command-line password.
    cfg=json.loads(config.read_text(encoding="utf-8"))
    if cfg["port"]!=5081 or cfg["expectedName"]!="koko-gateway.local":
        raise ValueError("Unexpected gateway configuration")
    ca=Path(cfg["caDer"]).read_bytes()
    if wifi_profile is None:
        ssid=input("Wi-Fi 2.4 GHz SSID: ")
        password=getpass.getpass("Wi-Fi password (not displayed or saved): ")
    else:
        ssid,password=load_wifi_profile(wifi_profile)
        print("Private Wi-Fi profile loaded (no credentials logged).",flush=True)
    boot=str(uuid.uuid4())
    # Validate ahead of physical grant without logging the packet.
    packet(cfg["deviceId"],boot,cfg["address"],cfg["deviceToken"],ssid,password,ca,int(time.time()*1000))
    dev=serial.Serial(port=None,baudrate=115200,timeout=0.15,write_timeout=1.5)
    dev.dtr=False;dev.rts=False;dev.port=port
    try:
        dev.open()
        print(f"Do not touch the LCD yet. Waiting for {revision} telemetry.",flush=True)
        end=time.monotonic()+60
        # Reject any unexpected device. A fresh grant after the open is required.
        dev.reset_input_buffer()
        seen=False
        while time.monotonic()<end:
            line=dev.readline(256).decode("ascii",errors="replace").strip()
            if line.startswith(revision+" state="):
                if "state=0 " in line:
                    if not seen:print("NOW hold the LCD for 2 seconds and release. Hold only once.",flush=True)
                    seen=True
                elif "state=3 " in line:raise RuntimeError("The robot is stopped and cannot be paired until it restarts. During a trial do not restart it, report this")
                elif "state=1 " in line and not seen:raise RuntimeError("The LCD was held before this script was ready. Do not hold it again, report this")
            if line==revision+" READY FOR USB PROVISION" and seen:
                print("LCD hold accepted. Do not touch the LCD any more.",flush=True)
                if revision=="H3":wait_for_quiet(dev,revision)
                data=packet(cfg["deviceId"],boot,cfg["address"],cfg["deviceToken"],ssid,password,ca,int(time.time()*1000))
                print(f"Sending {len(data)} bytes in paced USB chunks (no credentials logged).",flush=True)
                send_paced(dev,data)
                del data;password=""
                break
        else:raise RuntimeError("No matching trial local grant; sent nothing")
        end=time.monotonic()+20
        while time.monotonic()<end:
            line=dev.readline(256).decode("ascii",errors="replace").strip()
            if line==revision+" PROVISION ACCEPTED; WIFI STARTING":
                print(line);return
            if line.startswith(revision+" state="):print(line,flush=True)
            if line.startswith(revision+" STOPPED"):raise RuntimeError("Trial refused packet; do not reset or resend")
        raise RuntimeError("No provision acceptance; do not resend to this boot")
    finally:
        password="";dev.close()


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--send",action="store_true",required=True)
    parser.add_argument("--config",type=Path,required=True)
    parser.add_argument("--port",default="COM3")
    parser.add_argument("--revision",choices=("H27","H28","H29","H212","H213","H3"),default="H27")
    parser.add_argument("--wifi-profile",type=Path,help="Local user-bound DPAPI profile under KoKoBackup")
    args=parser.parse_args()
    try:
        send(args.config,args.port,args.revision,args.wifi_profile)
    except (ValueError, RuntimeError) as error:
        raise SystemExit(f"STOP: {error}") from None
