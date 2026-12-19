"""One exact H213 completed trial acceptance, metadata-only after owner approval.
Not a general expiry waiver. No writes or reset unless exact stopped evidence,
pinned PENDING image and reviewed previous recovery all match.
"""
import argparse
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import uuid

spec=importlib.util.spec_from_file_location("deploy",Path(__file__).with_name("Deploy-H213-Effects.py"))
D=importlib.util.module_from_spec(spec);spec.loader.exec_module(D)
READY_UPTIME=174473
OBSERVATION_HASH="0c27a772aca49b0a4169a9e06a2270ab906ebab160c4b4103934a279d972b2dd"
RADIO=re.compile(r"H213 radio attempts=(\d+) assoc=(\d+) ip=(\d+) disconnects=\d+ reason=\d+ ip_timeouts=\d+ start=0 reconnect=0 stop=0")
WSS=re.compile(r"H213 wss tcp=(\d+) tls=(\d+) ws=(\d+) sessions=(\d+) failures=\d+ stage=OPEN code=0 flags=00000000")

def receipt(folder):
    D.check_marker(folder,"attempt");D.check_marker(folder,"staged")
    for action in ("restore-attempt","accept-attempt"):
        D.require(not D.marker(folder,action).exists(),"Prior write attempt; review first")
    r=json.loads(D.marker(folder,"observation").read_text(encoding="utf-8"))
    D.require(set(r)==set(D.IDENTITY)|{"session","poses","touches","reactions","hostStop","readyUptime","radio","wss","visualConfirmation"} and
              all(r[k]==v for k,v in D.IDENTITY.items()) and r["poses"]==sorted(D.POSES) and
              uuid.UUID(r["session"]).int!=0 and r["hostStop"] is True and
              all(type(r[k]) is int and r[k]>=2 for k in ("touches","reactions")) and
              type(r["readyUptime"]) is int and r["readyUptime"]==READY_UPTIME and
              r["visualConfirmation"]=="owner not yet recorded","Exact completed observation differs")
    D.require(D.P.sha(json.dumps(r,sort_keys=True,separators=(",",":")).encode())==OBSERVATION_HASH,"Owner-reviewed observation hash differs")
    radio=RADIO.fullmatch(r["radio"]);wss=WSS.fullmatch(r["wss"])
    D.require(radio and wss and all(int(v)>0 for v in radio.groups()+wss.groups()),
              "Missing successful radio/WSS evidence")
    return r

def verify_stopped(dev,r,timeout=18,clock=time.monotonic):
    end=clock()+timeout;last=None;sample=None;radio_seen=False
    while clock()<end:
        line=D.H.read_line(dev)
        if line.startswith(("H213 BLOCKED","H212 ","H29 ","H1 ")):raise ValueError("Unexpected boot or firmware")
        m=D.STATUS.fullmatch(line)
        if m:
            state,ota,net,error,denies,review,uptime,heap,psram=m.groups();uptime=int(uptime)
            D.require(state=="3" and ota=="PENDING" and net=="STOPPED" and error=="0" and denies=="0" and
                      int(heap)>0 and int(psram)>0 and uptime>=r["readyUptime"] and
                      (review=="READY" if uptime<600000 else review=="WAIT"),"Not same completed stopped PENDING trial")
            sample=uptime;radio_seen=False
        elif sample is not None and line.startswith("H213 radio "):
            D.require(line==r["radio"],"Radio counters changed after completed observation");radio_seen=True
        elif sample is not None and line.startswith("H213 wss "):
            D.require(radio_seen and line==r["wss"],"Transport counters changed after completed observation")
            if last is not None:
                D.require(sample>last,"Uptime not increasing");return sample
            last=sample;sample=None;radio_seen=False
    raise ValueError("Two matching stopped telemetry samples not received")

def accept(dev,plan,folder,r,uptime):
    D.require(not D.marker(folder,"accept-attempt").exists(),"Acceptance already attempted")
    live=dev.read(0,D.FLASH,"pending.bin")
    D.require(live==plan.image(D.OtaState.PENDING),"Not exact PENDING image; no writes")
    D.H.save_once(D.marker(folder,"accept-attempt"),D.IDENTITY)
    expected=plan.image(D.OtaState.VALID)
    dev.write(D.META_START,expected[D.META_START:D.META_END],"valid-meta.bin")
    D.require(dev.read(0,D.FLASH,"valid.bin")==expected,"Full VALID mismatch; DO NOT BOOT")
    D.H.save_once(D.marker(folder,"accepted"),{**D.IDENTITY,"validFullSha256":D.PINS["h213ValidFullSha256"],
                  "readyUptime":r["readyUptime"],"stoppedUptime":uptime,"ownerVisualConfirmation":True})
    print("PASS exact H213 VALID full readback; protected bytes unchanged. Booting accepted image.",flush=True)
    dev.boot()

def monitor(folder,port):
    data=json.loads(D.marker(folder,"accepted").read_text(encoding="utf-8"))
    D.require(all(data.get(k)==v for k,v in D.IDENTITY.items()) and data["validFullSha256"]==D.PINS["h213ValidFullSha256"]
              and data["ownerVisualConfirmation"] is True,"Missing accepted image receipt")
    samples=[]
    with D.H.monitor(port) as dev:
        end=time.monotonic()+25
        while len(samples)<2 and time.monotonic()<end:
            line=D.H.read_line(dev)
            if line.startswith(("H213 BLOCKED","H212 ","H29 ","H1 ")):raise ValueError("Unexpected boot or firmware")
            m=D.STATUS.fullmatch(line)
            if not m:continue
            state,ota,net,error,denies,review,uptime,heap,psram=m.groups()
            D.require(state=="0" and ota=="VALID" and net=="IDLE" and error=="0" and denies=="0" and
                      int(heap)>0 and int(psram)>0,"Expected fresh H213 VALID/IDLE")
            D.require(not samples or int(uptime)>samples[-1],"Uptime not increasing")
            samples.append(int(uptime));print(line,flush=True)
    D.require(len(samples)==2,"No fresh VALID telemetry; leave USB connected and run --monitor")
    path=D.marker(folder,"valid-monitor")
    if not path.exists():D.H.save_once(path,{**D.IDENTITY,"validFullSha256":data["validFullSha256"],"uptimes":samples})
    print("PASS fresh H213 VALID telemetry. H213 accepted.",flush=True)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    mode=parser.add_mutually_exclusive_group(required=True)
    for action in ("plan","accept","monitor"):mode.add_argument("--"+action,action="store_true")
    parser.add_argument("--port",default="COM3")
    args=parser.parse_args();D.require(re.fullmatch(r"COM[1-9][0-9]*",args.port),"Expected COM port")
    source=Path.home()/"KoKoBackup"/D.FOLDER  # legacy recovery only; never write here
    folder=(D.P.PROJECT.parent/"KoKoBackup"/D.FOLDER).resolve()
    D.require(folder.drive.upper()=="D:" and not folder.is_relative_to(Path.home().resolve()),
              "Acceptance evidence must be on D:; no system drive writes")
    if args.monitor:monitor(folder,args.port);return
    plan=D.load(source);r=receipt(source)
    D.require(not D.marker(folder,"accept-attempt").exists(),"Acceptance already attempted on D:")
    print("New acceptance readbacks and journals:",folder,flush=True)
    print("PASS exact completed H213 observation at 174473 ms and pinned image plan.",flush=True)
    if args.plan:
        print("PASS offline acceptance plan. NO USB / NO WRITES.");return
    print("Only [0xe000,0xf000) may be written. Confirm only if all actual LCD poses, effects and smooth return were correct.",flush=True)
    D.require(input("Type ACCEPT H213 STABLE VISUALS to authorize: ")=="ACCEPT H213 STABLE VISUALS","Not authorized")
    with D.H.monitor(args.port) as dev:uptime=verify_stopped(dev,r)
    print(f"PASS two unchanged stopped PENDING samples, uptime={uptime}.",flush=True)
    folder.mkdir(parents=True,exist_ok=True)
    work=Path(tempfile.mkdtemp(prefix="h213-completed-accept-",dir=folder))
    print("Local evidence:",work,flush=True)
    device=D.Device(args.port,work,metadata_only=True);device.verify_identity()
    accept(device,plan,folder,r,uptime)
    monitor(folder,args.port)

if __name__=="__main__":
    try:main()
    except (OSError,ValueError,TypeError,KeyError,AttributeError,RuntimeError,subprocess.CalledProcessError,KeyboardInterrupt) as error:
        if isinstance(error,subprocess.CalledProcessError) and error.output:print(error.output)
        raise SystemExit(f"STOP: {error}. No automatic retry/recovery/reset. Leave USB connected and report.") from None
