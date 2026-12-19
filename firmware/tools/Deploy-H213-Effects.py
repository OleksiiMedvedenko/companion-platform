"""Exact H213 trial install, passive manual Studio observation and H212 recovery.
No acceptance in this package. Separate typed authorization for each write.
"""
import argparse
import http.client
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import uuid

from H29ImagePlan import APP_START, META_START, META_END, FLASH, OtaState, require

def imported(name, file):
    spec=importlib.util.spec_from_file_location(name,Path(__file__).with_name(file))
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

P=imported("h213_preflight","Prepare-H213-ReadOnly.py")
D=imported("h212_deploy","Deploy-H212-Expressions.py")
H=D.H
APP_END=P.APP_END
FOLDER="H213-before-dpohf_iu"
PINS={'mac': '7c:4f:ad:af:a7:a4', 'flashBytes': 16777216, 'h212LiveSha256': 'b568d637598c80dddfd21f7be74c19c89839916c39bbe867e796a7dd9100c845', 'h212RecoveryExtentSha256': '716f12649816a56165de6c48e249e4cf9f9377a233394c96ec66488d31889d2b', 'h212MetadataSha256': '27d37171903e36378b7298a5917998c7282bb21a270484860a7e83f41a00a214', 'h213AppSha256': '83c7699d59c8edf804207ff1b473717f2f0bcc9763a1d29d9904336b2bf11a7c', 'h213ContractHash': 'c1acc4a552fc41d3cfe0048d74710f01ef07eaaa3594af8eb76e64153a5fc097', 'h213NewFullSha256': '5f84a4e8d0aab3025ade7fae904803c76963d1445af9f9f73a284be893de7e70', 'h213PendingFullSha256': 'a1803acc42930260d6be67186e09a6199378e1eb37a6c1959625790740a2789e', 'h213ValidFullSha256': '0fc921f0eee299764f6a57627073a39111d691797f0dd94a57910dbfd91f90c9', 'appRange': [5308416, 6483968], 'metadataRange': [57344, 61440], 'protectedRegions': 'exact historical H212 VALID match', 'secureBoot': 'disabled', 'flashEncryption': 'disabled', 'flashType': 'quad', 'writes': 0, 'after': 'ROM loader; no reset'}
IDENTITY={"previous":PINS["h212LiveSha256"],"candidate":PINS["h213AppSha256"]}
POSES=set(D.POSES)
STATUS=re.compile(H.STATUS.pattern.replace("H29","H213"))

def marker(folder,name):
    return folder/("h213-"+name+".json")

def check_marker(folder,name):
    require(json.loads(marker(folder,name).read_text(encoding="utf-8"))==IDENTITY,
            "Missing matching H213 "+name+" marker")

def recovery(folder):
    require(json.loads((folder/"manifest.json").read_text(encoding="utf-8"))==PINS,
            "Recovery manifest differs")
    data=(folder/"h212-live-full.bin").read_bytes()
    require(len(data)==FLASH and P.sha(data)==PINS["h212LiveSha256"],"H212 recovery full image differs")
    for name,start,end,key in (
        ("h212-expanded-ota1-extent.bin",APP_START,APP_END,"h212RecoveryExtentSha256"),
        ("h212-otadata-sector2.bin",META_START,META_END,"h212MetadataSha256")):
        copy=(folder/name).read_bytes()
        require(copy==data[start:end] and P.sha(copy)==PINS[key],"H212 recovery copy differs")
    return data

def load(folder):
    previous=recovery(folder)
    require(json.loads((P.SCRATCH/"H213-preflight.txt").read_text(encoding="utf-8"))==PINS,"Reviewed preflight differs")
    plan=P.load_plan(folder.parent,P.SCRATCH)
    require(plan.original==previous and plan.app_end==APP_END,"Previous plan differs")
    for state,key in ((OtaState.NEW,"h213NewFullSha256"),(OtaState.PENDING,"h213PendingFullSha256"),
                      (OtaState.VALID,"h213ValidFullSha256")):
        require(P.sha(plan.image(state))==PINS[key],"Pinned full image differs")
    return plan

class Device(H.Device):
    # Override historical H29 extent guard; no modification of shared tools.
    def __init__(self,port,folder,metadata_only=False):
        require(re.fullmatch(r"COM[1-9][0-9]*",port),"Expected Windows COM port")
        self.port=port;self.folder=folder.resolve();self.metadata_only=metadata_only
        version=subprocess.check_output([sys.executable,"-m","esptool","version"],text=True)
        require(re.search(r"(?<!\w)v?5\.7\.0(?![\w.\-])",version),"Pinned esptool 5.7.0 required")

    def command(self,*args,reset=False):
        require(bool(args) and args[0] in ("get-security-info","flash-id","read-flash","write-flash"),"Command denied")
        require(not reset or args==("flash-id",),"Unexpected reset")
        if args[0] in ("get-security-info","flash-id"):
            require(len(args)==1,"Unexpected command arguments")
        else:
            require(len(args)==(4 if args[0]=="read-flash" else 3),"Unexpected command arguments")
            path=Path(args[-1])
            require(path.resolve()==path and path.parent==self.folder,"Path outside local operation folder")
            if args[0]=="read-flash":
                require((args[1],args[2]) in ((hex(0),hex(FLASH)),(hex(APP_START),hex(APP_END-APP_START)),
                    (hex(META_START),hex(META_END-META_START))),"Read outside reviewed ranges")
                require(not path.exists(),"Readback already exists")
            else:
                require(args[1] in (hex(APP_START),hex(META_START)),"Write outside authorized extent")
                require(not self.metadata_only or args[1]==hex(META_START),"Metadata only")
                require(path.stat().st_size==(APP_END-APP_START if args[1]==hex(APP_START) else META_END-META_START),
                        "Unexpected write extent")
        cmd=[sys.executable,"-m","esptool","--chip","esp32s3","--port",self.port,
             "--after","hard-reset" if reset else "no-reset",*map(str,args)]
        return subprocess.check_output(cmd,text=True,errors="replace",stderr=subprocess.STDOUT)

def install(device,plan,folder):
    require(not marker(folder,"attempt").exists() and not marker(folder,"staged").exists(),"Already attempted; STOP")
    print("1/4 Verifying exact live H212 (16 MiB)...",flush=True)
    require(device.read(0,FLASH,"before.bin")==plan.original,"Live flash differs from reviewed H212; no writes")
    H.save_once(marker(folder,"attempt"),IDENTITY)
    expected=plan.image(OtaState.NEW)
    print("2/4 Writing reviewed H213 OTA1 extent only...",flush=True)
    device.write(APP_START,expected[APP_START:APP_END],"app.bin")
    require(device.read(APP_START,APP_END-APP_START,"app-readback.bin")==expected[APP_START:APP_END],"App readback mismatch")
    print("3/4 Selecting NEW trial in second metadata sector...",flush=True)
    device.write(META_START,expected[META_START:META_END],"metadata.bin")
    print("4/4 Verifying all 16 MiB before boot...",flush=True)
    require(device.read(0,FLASH,"staged.bin")==expected,"Full staged mismatch; DO NOT BOOT")
    H.save_once(marker(folder,"staged"),IDENTITY)
    print("PASS exact H213 staged; booting PENDING once. Do not reset.",flush=True)
    device.boot()

def restore(device,previous,folder):
    check_marker(folder,"attempt")
    require(not marker(folder,"restore-attempt").exists(),"Recovery already attempted; STOP")
    live=device.read(0,FLASH,"before-restore.bin")
    require(len(live)==FLASH,"Unexpected read length")
    for start,end in ((0,META_START),(META_END,APP_START),(APP_END,FLASH)):
        require(live[start:end]==previous[start:end],"Protected region changed; no writes")
    H.save_once(marker(folder,"restore-attempt"),IDENTITY)
    if live!=previous:
        device.write(APP_START,previous[APP_START:APP_END],"restore-app.bin")
        require(device.read(APP_START,APP_END-APP_START,"restore-readback.bin")==previous[APP_START:APP_END],"Restore app mismatch")
        device.write(META_START,previous[META_START:META_END],"restore-meta.bin")
        require(device.read(0,FLASH,"restored.bin")==previous,"Recovery mismatch; DO NOT BOOT")
    print("PASS exact H212 VALID recovery; booting H212.",flush=True)
    device.boot()

class Observation:
    """Only records authenticated current-session ACKs, never sends commands."""
    def __init__(self):
        self.session=None
        self.poses=set()
        self.touch_base=self.reaction_base=0
        self.touches=self.reactions=0
        self.hostStop=False
        self.armedSeen=False
    def update(self,s):
        if not s["connected"]:
            return
        require(s["expressionsSupported"],"No negotiated expression support")
        session=s["sessionId"]
        require(uuid.UUID(session).int!=0,"Invalid session")
        if self.session is None:
            require(not s["armed"] and s["muted"] and s["lastExpression"] is None,
                    "Begin observer before using Arm display; no fresh manual session")
            self.session=session
            self.touch_base=s["touchCount"]
            self.reaction_base=s["lcdReactionsApplied"]
            print("OBSERVING: open Physical KoKo and use Arm display, then all 12 poses.",flush=True)
        require(session==self.session,"Session changed; no combined evidence")
        require(s["touchCount"]>=self.touch_base and s["lcdReactionsApplied"]>=self.reaction_base,
                "Counters regressed")
        self.touches=s["touchCount"]-self.touch_base
        self.reactions=s["lcdReactionsApplied"]-self.reaction_base
        if s["armed"]:
            self.armedSeen=True
            self.hostStop=False
            a=s["lastExpression"]
            if isinstance(a,dict) and a.get("result")=="applied" and a.get("pose") in POSES and a["pose"] not in self.poses:
                self.poses.add(a["pose"])
                print(f"Studio ACK observed: {a['pose']} ({len(self.poses)}/12)",flush=True)
                if self.poses==POSES:
                    print("All 12 ACKs seen. If the visuals are correct, tap LCD twice separately and click Stop robot output.",flush=True)
        elif self.armedSeen and s["muted"]:
            if not self.hostStop and self.poses==POSES and self.reactions>=2 and self.touches>=2:
                print("All ACKs, touch reactions and Host Stop observed. If satisfied visually, hold LCD 2 s and release.",flush=True)
            self.hostStop=True
    def complete(self):
        return self.session is not None and self.poses==POSES and self.touches>=2 and self.reactions>=2 and self.hostStop

class Observer(D.Operator):
    # The inherited status() only invokes call("physical-status"). Reject POSTs.
    def call(self,action,session=None):
        require(action=="physical-status" and session is None,"Observer may only read status")
        return super().call(action,session)

def observe(folder,port):
    check_marker(folder,"attempt");check_marker(folder,"staged")
    require(not marker(folder,"observation").exists(),"Observation already recorded")
    obs=Observation()
    op=Observer(folder.parent/"H27-private")
    last=0
    ready_sample=None
    radio=None
    print("Passive observation only: use Studio, no prompts per pose. Do not restart or reset.",flush=True)
    with H.monitor(port) as dev:
        while True:
            # Provisioning already completed. Do not send USB bytes or commands.
            try: obs.update(op.status())
            except (OSError,http.client.HTTPException):
                pass
            line=H.read_line(dev)
            if line.startswith(("H213 BLOCKED","H212 ","H29 ","H1 ")):
                raise ValueError("Unexpected boot or firmware")
            m=STATUS.fullmatch(line)
            if m:
                state,ota,net,error,denies,review,uptime,heap,psram=m.groups()
                uptime=int(uptime)
                require(ota=="PENDING" and error=="0" and denies=="0" and int(heap)>0 and int(psram)>0,
                        "Not healthy H213 PENDING")
                require(uptime>last,"Uptime did not increase")
                last=uptime
                require(uptime<600000,"Trial expired; no acceptance")
                if state=="3":
                    require(net=="STOPPED" and review=="READY" and obs.complete(),"Stopped without complete manual evidence")
                    ready_sample=uptime;radio=None
                    print(line,flush=True)
                else:
                    require(ready_sample is None,"Unexpected resumed output")
                    require(state=="2","Pair first, then open observer")
            elif ready_sample is not None and line.startswith("H213 radio "):
                radio=line
            elif ready_sample is not None and radio is not None and line.startswith("H213 wss "):
                record={**IDENTITY,"session":obs.session,"poses":sorted(obs.poses),
                        "touches":obs.touches,"reactions":obs.reactions,"hostStop":obs.hostStop,
                        "readyUptime":ready_sample,"radio":radio,"wss":line,
                        "visualConfirmation":"owner not yet recorded"}
                H.save_once(marker(folder,"observation"),record)
                print("PASS passive observation: 12 ACKs, two touches/reactions, Host Stop and physical hold. PENDING stopped; do not reset.",flush=True)
                print("Send H213 observation JSON and say whether all physical visuals/return were correct. No acceptance or writes.",flush=True)
                return

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    mode=parser.add_mutually_exclusive_group(required=True)
    for action in ("plan","install","restore","observe"):mode.add_argument("--"+action,action="store_true")
    parser.add_argument("--port",default="COM3")
    args=parser.parse_args();require(re.fullmatch(r"COM[1-9][0-9]*",args.port),"Expected COM port")
    folder=Path.home()/"KoKoBackup"/FOLDER
    previous=recovery(folder)
    plan=None if args.restore else load(folder)
    if args.plan:
        print("PASS pinned H212 full recovery and H213 NEW/PENDING/VALID hashes. NO USB / NO WRITES.");return
    if args.observe:
        observe(folder,args.port);return
    if args.install:require(not marker(folder,"attempt").exists(),"Already attempted")
    else:check_marker(folder,"attempt")
    phrase="INSTALL H213 TRIAL" if args.install else "RESTORE H212 FROM H213"
    print(f"Write ranges: [{APP_START:#x},{APP_END:#x}) and [{META_START:#x},{META_END:#x})",flush=True)
    require(input("Type "+phrase+" to authorize: ")==phrase,"Not authorized")
    work=Path(tempfile.mkdtemp(prefix="h213-operation-",dir=folder))
    print("Local evidence:",work,flush=True)
    device=Device(args.port,work);device.verify_identity()
    if args.install:install(device,plan,folder)
    else:restore(device,previous,folder)

if __name__=="__main__":
    try:main()
    except (OSError,ValueError,TypeError,KeyError,AttributeError,RuntimeError,http.client.HTTPException,subprocess.CalledProcessError,KeyboardInterrupt) as error:
        if isinstance(error,subprocess.CalledProcessError) and error.output:print(error.output)
        raise SystemExit(f"STOP: {error}. No automatic retry/recovery/reset. Leave USB connected and report.") from None
