"""READ ONLY: verify identity/security, capture exact live H1.2 RC flash locally.
No flash writes, erases, eFuse changes, or app boot. Leaves ROM loader active.
"""
import argparse
import binascii
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

FLASH=0x1000000
OTA1=0x510000
END=0xa00000
H1_SIZE=481184
H1_HASH="1d8979d75101be92b2bc02fd0e8705a1a6d18e8bfae6a1fb75bb30200aaef0c1"
BASE_NAME="rc-before-20261218-103330.bin"
BASE_HASH="d88f3c14711f11519ac80805c77840fcc115b71070e3435dcadd5576e857d0f1"
PART_HASH="48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b"
PROJECT=Path(__file__).resolve().parents[2]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(condition,message):
    if not condition:raise ValueError(message)


def ota_record(sequence,state):
    return struct.pack("<I20sII",sequence,b"\xff"*20,state,
                       binascii.crc32(struct.pack("<I",sequence),0xffffffff))+b"\xff"*(4096-32)


def compare_live(live,baseline,app_size=H1_SIZE,app_hash=H1_HASH):
    require(len(live)==len(baseline)==FLASH,"Wrong flash snapshot size")
    require(live[0xd000:0xf000]==ota_record(1,2)+ota_record(2,2),
            "Expected factory OTA0 VALID + H1 OTA1 VALID with exact records")
    require(sha(live[OTA1:OTA1+app_size])==app_hash,"Live OTA1 is not the accepted H1.2 RC image")
    for label,lo,hi in (
        ("bootloader/table",0,0x9000),("NVS/calibration",0x9000,0xd000),
        ("PHY/reserved",0xf000,0x20000),("factory OTA0",0x20000,OTA1),
        ("assets/coredump/reserved",END,FLASH)):
        require(live[lo:hi]==baseline[lo:hi],f"Protected region changed: {label}; review before any write")


def esptool(port,*args):
    cmd=[sys.executable,"-m","esptool","--chip","esp32s3","--port",port,"--after","no-reset",*map(str,args)]
    # Only read-only operations are allowed in this script.
    require(args[0] in ("get-security-info","flash-id","read-flash"),"Read-only command guard")
    return subprocess.check_output(cmd,text=True,errors="replace",stderr=subprocess.STDOUT)


def prepare(port,mac,backup_dir):
    base=(backup_dir/BASE_NAME).read_bytes()
    require(len(base)==FLASH and sha(base)==BASE_HASH,"Reviewed pre-H1 baseline missing or hash differs")
    scratch=PROJECT.parent/"KoKo-Temp"
    candidate=scratch/"H27-trial-app.bin"
    review=(scratch/"H27-trial-review.txt").read_text(encoding="utf-8")
    app=candidate.read_bytes()
    require(len(app)>H1_SIZE and len(app)<=END-OTA1 and app[0]==0xe9,"Wrong trial app image")
    require("app SHA256: "+sha(app) in review and "partitions SHA256: "+PART_HASH in review,
            "Trial app/review mismatch")
    version=subprocess.check_output([sys.executable,"-m","esptool","version"],text=True,errors="replace")
    require(re.search(r"\b5\.7\.0\b",version),"Expected esptool 5.7.0")
    print("READ ONLY COM3/selected port; no reset at end, no writes. Reading 16 MiB takes about 75 seconds.",flush=True)
    security=esptool(port,"get-security-info")
    require(re.search(r"(?im)^\s*MAC:\s*"+re.escape(mac)+r"\s*$",security),"Wrong device MAC or unreadable identity")
    require("Secure Boot: Disabled" in security and "Flash Encryption: Disabled" in security,
            "Security configuration differs from reviewed device")
    flash=esptool(port,"flash-id")
    require(re.search(r"Detected flash size:\s*16MB",flash) and "quad (4 data lines)" in flash,
            "Flash geometry differs")
    stamp=datetime.now().strftime("%Y%m%d-%H%M%S")
    folder=backup_dir/f"H27-before-{stamp}"
    folder.mkdir(exist_ok=False)
    snapshot=folder/"h1-live-full.bin"
    print("Reading exact live image to local recovery folder. Do not disconnect.",flush=True)
    esptool(port,"read-flash","0x0","0x1000000",snapshot)
    live=snapshot.read_bytes()
    # Store only local recovery bytes; never send raw snapshot to chat/Git.
    print("Live SHA256="+sha(live),flush=True)
    compare_live(live,base)
    (folder/"h1-ota1-full.bin").write_bytes(live[OTA1:END])
    (folder/"h1-otadata-sector2.bin").write_bytes(live[0xe000:0xf000])
    details={
        "mac":mac,"port":port,"flashBytes":FLASH,"liveSha256":sha(live),
        "reviewedBaselineSha256":sha(base),"h1AppSha256":H1_HASH,
        "h1SlotSha256":sha(live[OTA1:END]),"h1MetaSectorSha256":sha(live[0xe000:0xf000]),
        "trialAppSha256":sha(app),"trialAppBytes":len(app),"partitionSha256":PART_HASH,
        "snapshotPath":str(snapshot.resolve()),
        "secureBoot":"disabled","flashEncryption":"disabled","flashType":"quad",
        "protectedRegions":"exact match","state":"H1 OTA1 VALID; factory OTA0 VALID",
        "writes":0,"after":"ROM loader; no reset"
    }
    (folder/"manifest.json").write_text(json.dumps(details,indent=2),encoding="utf-8")
    (scratch/"H27-preflight.txt").write_text(json.dumps(details,indent=2)+"\n",encoding="utf-8")
    print("PASS read-only preflight; full H1 recovery snapshot and sector/slot copies:",folder)
    print("PASS H1 image and both VALID records; protected factory regions exactly match historical baseline.")
    print("PASS H27 app hash, identity, security and 16 MB flash. ROM loader remains active. NO DEPLOYMENT APPROVAL.")
    print("Send H27-preflight.txt and H27-trial-review.txt only; never raw backups.")
    return details


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port",default="COM3")
    parser.add_argument("--mac",required=True)
    parser.add_argument("--backup",type=Path,default=Path.home()/"KoKoBackup")
    args=parser.parse_args()
    try:
        require(bool(re.fullmatch(r"[a-f0-9]{2}(?::[a-f0-9]{2}){5}",args.mac)),"Expected MAC format")
        prepare(args.port,args.mac,args.backup)
    except (OSError,ValueError,subprocess.CalledProcessError) as error:
        if isinstance(error,subprocess.CalledProcessError) and error.output:print(error.output)
        raise SystemExit(f"STOP: {error}. No writes attempted. If USB was used, device may be in ROM loader.")
