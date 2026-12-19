"""Pinned H29 install / single trial retry / physical review / acceptance / recovery.
All writes require explicit operation-specific consent. No bootloader, NVS,
partition table, eFuse, factory image, Wi-Fi or firewall modifications.
"""
import argparse
from contextlib import contextmanager
from datetime import datetime
import hashlib
import http.client
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import uuid

from H29ImagePlan import ImagePlan, OtaState, FLASH, APP_START, META_START, META_END, ota_record, require

PROJECT=Path(__file__).resolve().parents[2]
SCRATCH=PROJECT.parent/"KoKo-Temp"
MAC="7c:4f:ad:af:a7:a4"
BACKUP_NAME="H27-before-20261218-165307"
APP_SIZE=1168704
APP_END=0x62E000
H1_SIZE=481184
APP_HASH="928a31d2a8927a1a4ab50b3d30a8e50d1e1a8c77898c7b26203fe8e9ccb8f32f"
ELF_HASH="196fd0864d0fb851a1e862823259900b0b283cd197a7d32be390648ce7eafb4d"
REPORT_HASH="e86c9e2c0a0e8927fe509eade47179672c5b30d2e7a59fcbd60f93452f892686"
PINS={
    "liveSha256":"83258d34cf80c1233e2fcd3b4a2267161b6d482147d2b8b7bb8466aa7a23211e",
    "reviewedBaselineSha256":"d88f3c14711f11519ac80805c77840fcc115b71070e3435dcadd5576e857d0f1",
    "h1AppSha256":"1d8979d75101be92b2bc02fd0e8705a1a6d18e8bfae6a1fb75bb30200aaef0c1",
    "h1SlotSha256":"b4e2c776335be8ad0c5fd00e435e8921ef6c6aff1a7642a289eb13695ae5bac5",
    "h1MetaSectorSha256":"27d37171903e36378b7298a5917998c7282bb21a270484860a7e83f41a00a214",
    "trialAppSha256":"5b71f4ebd40d580d5f54b9410bd6a1106ed2c880d6fb42adeeec474ccde65c1f", # H27 original manifest
    "partitionSha256":"48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b",
}
IDENTITY={"trial":APP_HASH,"baseline":PINS["liveSha256"]}
STATUS=re.compile(r"H29 state=(\d+) ota=(PENDING|VALID) net=([A-Z]+) error=(-?\d+) guard_denies=(\d+) review=(WAIT|HOLD_STOP|READY) uptime_ms=(\d+) heap=(\d+) psram=(\d+)")
ATTEMPTS=re.compile(r"H29 radio attempts=(\d+) assoc=.*")


def sha(data):return hashlib.sha256(data).hexdigest()


def baseline(folder):
    meta=json.loads((folder/"manifest.json").read_text(encoding="utf-8"))
    require(all(meta.get(k)==v for k,v in PINS.items()) and meta.get("mac")==MAC and
            meta.get("flashBytes")==FLASH and meta.get("trialAppBytes")==1165216 and meta.get("writes")==0 and
            meta.get("secureBoot")==meta.get("flashEncryption")=="disabled","Original H27/H1 recovery manifest differs")
    full=(folder/"h1-live-full.bin").read_bytes()
    slot=(folder/"h1-ota1-full.bin").read_bytes()
    sector=(folder/"h1-otadata-sector2.bin").read_bytes()
    require(len(full)==FLASH and sha(full)==PINS["liveSha256"] and
            slot==full[APP_START:0xA00000] and sha(slot)==PINS["h1SlotSha256"] and
            sector==full[META_START:META_END] and sha(sector)==PINS["h1MetaSectorSha256"] and
            sha(full[APP_START:APP_START+H1_SIZE])==PINS["h1AppSha256"] and
            full[0xD000:META_END]==ota_record(1,OtaState.VALID)+ota_record(2,OtaState.VALID),"H1 recovery bytes differ")
    return full


def candidate(original):
    app=(SCRATCH/"H29-stable-app.bin").read_bytes()
    report=(SCRATCH/"H29-stable-review.txt").read_bytes()
    require(len(app)==APP_SIZE and sha(app)==APP_HASH and sha(report)==REPORT_HASH,"H29 reviewed app/report hash differs; do not rebuild or substitute")
    require(app[176:208]==bytes.fromhex(ELF_HASH) and
            all(s in report.decode("utf-8") for s in ("ELF SHA256="+ELF_HASH,"app SHA256: "+APP_HASH,
                "partitions SHA256: "+PINS["partitionSha256"],"H2.9 STABLE CANDIDATE - NOT APPROVED")),"H29 review mismatch")
    plan=ImagePlan(original,app)
    require(plan.app_end==APP_END,"Unexpected H29 sector extent")
    return plan


def save_once(path,value):
    with path.open("x",encoding="utf-8") as handle:
        json.dump(value,handle,indent=2);handle.flush();os.fsync(handle.fileno())


def check_marker(path):
    require(path.is_file() and json.loads(path.read_text(encoding="utf-8"))==IDENTITY,"Missing matching H29 marker: "+path.name)


class Device:
    def __init__(self,port,folder,metadata_only=False):
        self.port=port;self.folder=folder.resolve();self.metadata_only=metadata_only
        version=subprocess.check_output([sys.executable,"-m","esptool","version"],text=True)
        require(re.search(r"\b5\.7\.0\b",version),"Pinned esptool 5.7.0 required")

    def command(self,*args,reset=False):
        require(args[0] in ("get-security-info","flash-id","read-flash","write-flash"),"Command denied")
        require(not reset or args==("flash-id",),"Unexpected reset")
        if args[0]=="write-flash":
            require(len(args)==3 and args[1] in (hex(APP_START),hex(META_START)),"Write outside authorized extent")
            require(not self.metadata_only or args[1]==hex(META_START),"This operation permits metadata only")
            path=Path(args[2]);require(path.resolve()==path and path.parent==self.folder and
                path.stat().st_size==(APP_END-APP_START if args[1]==hex(APP_START) else META_END-META_START),"Unexpected write extent")
        cmd=[sys.executable,"-m","esptool","--chip","esp32s3","--port",self.port,
             "--after","hard-reset" if reset else "no-reset",*map(str,args)]
        return subprocess.check_output(cmd,text=True,errors="replace",stderr=subprocess.STDOUT)

    def verify_identity(self):
        info=self.command("get-security-info")
        require(re.search(r"(?im)^\s*MAC:\s*"+re.escape(MAC)+r"\s*$",info) and
                "Secure Boot: Disabled" in info and "Flash Encryption: Disabled" in info,"Unknown device/security state")
        info=self.command("flash-id")
        require("Detected flash size: 16MB" in info and "quad (4 data lines)" in info,"Unexpected flash geometry")

    def read(self,offset,length,name):
        path=self.folder/name
        self.command("read-flash",hex(offset),hex(length),path)
        data=path.read_bytes();require(len(data)==length,"Short flash readback")
        return data

    def write(self,offset,data,name):
        path=self.folder/name;path.write_bytes(data)
        print(self.command("write-flash",hex(offset),path),flush=True)

    def boot(self):print(self.command("flash-id",reset=True),flush=True)


def install(device,plan,journal,staged):
    require(not journal.exists() and not staged.exists(),"Already attempted; review/recover instead")
    expected=plan.image(OtaState.NEW)
    print("1/4 Verifying exact live H1 baseline (16 MiB, about 75 seconds)...",flush=True)
    require(device.read(0,FLASH,"before.bin")==plan.original,"Live flash differs from reviewed H1 snapshot")
    save_once(journal,IDENTITY)
    print("2/4 Writing reviewed OTA1 sectors. Do not disconnect.",flush=True)
    device.write(APP_START,plan.app_sectors,"h29-app-sectors.bin")
    require(device.read(APP_START,len(plan.app_sectors),"app-readback.bin")==plan.app_sectors,"OTA1 readback mismatch")
    print("3/4 Selecting NEW trial in second metadata sector.",flush=True)
    device.write(META_START,expected[META_START:META_END],"new-metadata.bin")
    print("4/4 Checking entire flash before first boot (about 75 seconds)...",flush=True)
    require(device.read(0,FLASH,"staged.bin")==expected,"Staged flash differs; DO NOT BOOT")
    save_once(staged,IDENTITY)
    print("PASS H29 staged exactly; booting PENDING once. Do not reset or power off before review.",flush=True)
    device.boot()



def retry(device,plan,journal,staged,marker):
    # The reviewed binary is already installed. No app-sector rewrite and no
    # reuse of a previous review receipt or acceptance attempt.
    check_marker(journal);check_marker(staged)
    require(not marker.exists() and not (journal.parent/"h29-review.json").exists() and
            not (journal.parent/"h29-accept-attempt.json").exists(),"Retry already attempted or review/acceptance exists")
    print("1/3 Checking exact existing H29 trial (16 MiB, about 75 seconds)...",flush=True)
    live=device.read(0,FLASH,"before-retry.bin")
    pending=plan.image(OtaState.PENDING)
    aborted=bytearray(pending);aborted[META_START:META_END]=ota_record(2,4)
    require(live==pending or live==aborted,"Expected exact H29 PENDING/ABORTED image; no writes")
    expected=plan.image(OtaState.NEW)
    save_once(marker,IDENTITY)
    print("2/3 Selecting the same H29 app for one new trial. Metadata only.",flush=True)
    device.write(META_START,expected[META_START:META_END],"retry-metadata.bin")
    print("3/3 Verifying all 16 MiB before boot (about 75 seconds)...",flush=True)
    require(device.read(0,FLASH,"retry-staged.bin")==expected,"Unexpected retry flash bytes; DO NOT BOOT")
    print("PASS H29 retry staged exactly; booting same PENDING app once. Do not reset again.",flush=True)
    device.boot()


def accept(device,plan,journal,staged,marker):
    check_marker(journal);check_marker(staged)
    require(not marker.exists(),"Acceptance already attempted; observe or restore")
    print("1/3 Reading exact post-exercise PENDING image (about 75 seconds)...",flush=True)
    sector,expected=plan.accept(device.read(0,FLASH,"pending.bin"))
    save_once(marker,IDENTITY)
    print("2/3 Confirming OTA1 VALID. Only second 4 KiB metadata sector is written.",flush=True)
    device.write(META_START,sector,"valid-metadata.bin")
    print("3/3 Verifying all 16 MiB before reboot (about 75 seconds)...",flush=True)
    require(device.read(0,FLASH,"valid.bin")==expected,"Unexpected VALID flash bytes; DO NOT BOOT")
    print("PASS exact H29 VALID image and unchanged protected storage. Booting accepted app.",flush=True)
    device.boot()


def restore(device,original,journal):
    check_marker(journal)
    print("1/4 Reading live flash before recovery (about 75 seconds)...",flush=True)
    live=device.read(0,FLASH,"before-restore.bin")
    require(len(live)==len(original)==FLASH,"Unexpected flash length")
    for start,end in ((0,META_START),(META_END,APP_START),(APP_END,FLASH)):
        require(live[start:end]==original[start:end],f"Protected bytes differ in {start:#x}..{end:#x}; STOP without writes")
    if live!=original:
        print("2/4 Restoring exact H1 OTA1 extent.",flush=True)
        old=original[APP_START:APP_END];device.write(APP_START,old,"restore-app.bin")
        require(device.read(APP_START,len(old),"restore-app-readback.bin")==old,"H1 app readback mismatch")
        print("3/4 Restoring exact original H1 VALID metadata.",flush=True)
        device.write(META_START,original[META_START:META_END],"restore-metadata.bin")
        print("4/4 Checking entire restored flash (about 75 seconds)...",flush=True)
        require(device.read(0,FLASH,"restored.bin")==original,"H1 restoration mismatch; DO NOT BOOT")
    print("PASS exact H1 recovery. Booting H1.2 RC.",flush=True);device.boot()
    journal.rename(journal.with_name("h29-attempt-restored-"+datetime.now().strftime("%Y%m%d-%H%M%S")+".json"))


@contextmanager
def monitor(port):
    import serial
    dev=serial.Serial(port=None,baudrate=115200,timeout=0.25)
    dev.dtr=False;dev.rts=False;dev.port=port
    try:
        dev.open();dev.reset_input_buffer();yield dev
    finally:dev.close()


def parse_status(line):
    match=STATUS.fullmatch(line)
    if not match:return None
    state,ota,net,error,denies,review,uptime,heap,psram=match.groups()
    result={"state":int(state),"ota":ota,"net":net,"error":int(error),"denies":int(denies),
            "review":review,"uptime":int(uptime),"heap":int(heap),"psram":int(psram)}
    require(result["denies"]==0 and result["heap"]>0 and result["psram"]>0,"Guard/resource failure; STOP")
    return result


def read_line(dev):return dev.readline(512).decode("ascii",errors="replace").strip()


def await_status(dev,predicate,timeout=15):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        line=read_line(dev);status=parse_status(line)
        if status:
            if predicate(status):print(line,flush=True);return status
        elif line.startswith("H29 BLOCKED"):raise ValueError(line)
    raise ValueError("Expected fresh H29 telemetry not received; no writes")


def ready_status(dev,timeout=15):
    return await_status(dev,lambda s:s["state"]==3 and s["ota"]=="PENDING" and
                        s["net"]=="STOPPED" and s["review"]=="READY" and s["uptime"]<600000,timeout)


class Operator:
    def __init__(self,private):
        self.token=json.loads((private/"operator.json").read_text(encoding="utf-8"))["operatorToken"]
        require(isinstance(self.token,str) and re.fullmatch(r"[a-f0-9]{64}",self.token),"Invalid operator pairing")

    def request(self,action):
        require(action in ("status","arm","greet","stop"),"Invalid operator action")
        conn=http.client.HTTPConnection("127.0.0.1",5080,timeout=3)
        try:
            conn.request("GET" if action=="status" else "POST","/device/operator/"+action,
                         headers={"Authorization":"Bearer "+self.token})
            result=conn.getresponse();data=result.read(4097)
            require(len(data)<=4096 and result.status==(200 if action=="status" else 202),f"Operator {action} refused: HTTP {result.status}")
            if action!="status":return None
            status=json.loads(data)
            require(isinstance(status,dict) and set(status)=={"connected","sessionId","armed","muted","touchCount","freeHeap","freePsram","lastDisplayAck"},"Unexpected operator status")
            require(type(status["connected"]) is type(status["armed"]) is type(status["muted"]) is bool and
                    type(status["touchCount"]) is int and status["touchCount"]>=0,"Invalid operator status types")
            if status["connected"]:require(uuid.UUID(status["sessionId"]).int!=0,"Invalid session identity")
            return status
        finally:conn.close()

    def wait(self,predicate,seconds):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            try:status=self.request("status")
            except (OSError,http.client.HTTPException):time.sleep(0.5);continue
            if predicate(status):return status
            time.sleep(0.3)
        raise ValueError("Expected gateway state not reached")


def describe(label,s):
    print(label,json.dumps({k:s[k] for k in ("connected","sessionId","armed","muted","touchCount","lastDisplayAck")}),flush=True)


def await_attempts(dev,minimum,timeout,disconnected=False):
    end=time.monotonic()+timeout
    last=None;reported=None
    while time.monotonic()<end:
        line=read_line(dev);status=parse_status(line)
        if status:
            require(status["ota"]=="PENDING" and status["state"]==2 and status["uptime"]<600000,"Pending network trial stopped or expired")
            last=status
        match=ATTEMPTS.fullmatch(line)
        if last and match and disconnected and int(match[1])!=reported:
            reported=int(match[1]);print(f"Radio attempts: {reported}/{minimum}; keep Host stopped.",flush=True)
        if last and match and int(match[1])>=minimum and (not disconnected or last["net"]!="CONNECTED"):
            return int(match[1])
    raise ValueError("Expected H29 radio retry count not observed")


def await_touches(operator,session,baseline):
    last=baseline
    def observed(status):
        nonlocal last
        require(status["connected"] and status["sessionId"]==session and status["armed"],
                "Session stopped during LCD test; no further gestures or commands")
        count=status["touchCount"]
        require(count>=last,"LCD count decreased")
        if count>last:
            print(f"LCD TAP received: {count-baseline}/2. Release fully; wait 2 seconds.",flush=True)
            last=count
        return count>=baseline+2
    return operator.wait(observed,30)


def exercise(port,folder,private):
    check_marker(folder/"h29-attempt.json");check_marker(folder/"h29-staged.json")
    review=folder/"h29-review.json";require(not review.exists(),"Physical review already recorded")
    operator=Operator(private)
    with monitor(port) as dev:
        initial=operator.wait(lambda s:s["connected"] and not s["armed"] and s["muted"],45)
        describe("INITIAL",initial)
        before=await_attempts(dev,1,10)
        print("In the separate Host window press Ctrl+C NOW. Wait for the restart prompt; do not touch the robot yet.",flush=True)
        after=await_attempts(dev,max(5,before+4),90,disconnected=True)
        print(f"PASS stable retry count: {before} -> {after}. Start the same Host again NOW.",flush=True)
        fresh=operator.wait(lambda s:s["connected"] and s["sessionId"]!=initial["sessionId"] and not s["armed"] and s["muted"] and s["lastDisplayAck"] is None,90)
        describe("FRESH",fresh);session=fresh["sessionId"]
        # On an interrupted/failed exercise, request Stop once if our arm may
        # have succeeded. Never resend a greeting or rearm automatically.
        stopped_ok=False
        try:
            operator.request("arm")
            operator.wait(lambda s:s["connected"] and s["sessionId"]==session and s["armed"],5)
            print("Watch the physical LCD now. Sending greeting once.",flush=True)
            operator.request("greet")
            greet=operator.wait(lambda s:s["connected"] and s["sessionId"]==session and s["armed"] and s["lastDisplayAck"]=="applied",5)
            describe("GREETING",greet)
            require(input("Did the physical face visibly change? Type YES: ")=="YES","Physical display not confirmed")
            print("Tap the physical LCD for 0.1-0.5 seconds and lift your finger completely. Wait for LCD TAP received, then wait 2 seconds and tap again. A hold of 2 seconds stops the trial.",flush=True)
            touched=await_touches(operator,session,greet["touchCount"])
            describe("LCD",touched)
            operator.request("stop")
            stopped=operator.wait(lambda s:s["connected"] and s["sessionId"]==session and not s["armed"] and s["muted"],5)
            stopped_ok=True;describe("HOST STOP",stopped)
        finally:
            if not stopped_ok:
                try:operator.request("stop")
                except (OSError,ValueError,RuntimeError,http.client.HTTPException):
                    print("Host Stop unavailable; hold the physical LCD to stop locally. No reset.",flush=True)
        require(input("Is physical face now neutral (still blinking is OK)? Type YES: ")=="YES","Visible Stop not confirmed")
        dev.reset_input_buffer()
        await_status(dev,lambda s:s["state"]==2 and s["ota"]=="PENDING" and s["review"]=="HOLD_STOP",10)
        print("Hold physical LCD at least 2 seconds, then release. This stops local radio, does not mark VALID.",flush=True)
        dev.reset_input_buffer();ready=ready_status(dev,45)
        save_once(review,{**IDENTITY,"initialSession":initial["sessionId"],"session":session,"attemptsBefore":before,
                          "attemptsAfter":after,"touches":touched["touchCount"]-greet["touchCount"],"displayAck":"applied",
                          "hostStop":True,"physicalConfirmed":True,"uptime":ready["uptime"]})
    print("PASS H29 live review; pending radio stopped, flash not changed. Do NOT reset or turn off. Send this result.",flush=True)


def verify_review(folder,port):
    receipt=json.loads((folder/"h29-review.json").read_text(encoding="utf-8"))
    require(all(receipt.get(k)==v for k,v in IDENTITY.items()) and receipt["displayAck"]=="applied" and
            receipt["physicalConfirmed"] is True and receipt["hostStop"] is True and
            receipt["touches"]>=2 and receipt["attemptsAfter"]>=max(5,receipt["attemptsBefore"]+4) and
            uuid.UUID(receipt["initialSession"])!=uuid.UUID(receipt["session"]),"Missing complete H29 physical review receipt")
    with monitor(port) as dev:
        ready=ready_status(dev)
        require(receipt["uptime"]<=ready["uptime"]<600000,"Review is not from the current PENDING boot")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    actions=parser.add_mutually_exclusive_group(required=True)
    for name in ("plan","install","retry","exercise","accept","restore","monitor"):
        actions.add_argument("--"+name,action="store_true")
    parser.add_argument("--port",default="COM3")
    args=parser.parse_args();require(re.fullmatch(r"COM[1-9][0-9]*",args.port),"Expected Windows COM port")
    folder=Path.home()/"KoKoBackup"/BACKUP_NAME
    private=Path.home()/"KoKoBackup"/"H27-private"
    journal=folder/"h29-attempt.json";staged=folder/"h29-staged.json";accepted=folder/"h29-accept-attempt.json"
    require(not (folder/"h27-attempt.json").exists() and not (folder/"h28-attempt.json").exists(),"Prior trial recovery not completed")
    if args.monitor:
        with monitor(args.port) as dev:
            first=await_status(dev,lambda s:s["ota"]=="VALID",20)
            await_status(dev,lambda s:s["ota"]=="VALID" and s["uptime"]>first["uptime"],10)
        print("PASS observed H29 VALID telemetry. Check the physical face and short tap yourself.");return
    original=baseline(folder)
    plan=None if args.restore else candidate(original)
    if args.plan:
        print(f"PASS pinned H1 snapshot and H29 app/report; OTA1 [{APP_START:#x},{APP_END:#x}), metadata [{META_START:#x},{META_END:#x}). NO USB / NO WRITES.");return
    if args.exercise:exercise(args.port,folder,private);return
    if args.install:
        require(not journal.exists() and not staged.exists() and not list(folder.glob("h29-attempt-restored-*.json")),"H29 already attempted; no automatic retry")
        keyword="INSTALL H29 TRIAL";ranges=f"[{APP_START:#x},{APP_END:#x}) and [{META_START:#x},{META_END:#x})"
    elif args.retry:
        check_marker(journal);check_marker(staged)
        retry_marker=folder/"h29-retry-attempt.json"
        require(not retry_marker.exists() and not accepted.exists() and not (folder/"h29-review.json").exists(),"H29 retry not permitted")
        keyword="RETRY H29 TRIAL";ranges=f"[{META_START:#x},{META_END:#x}) only"
    elif args.accept:
        check_marker(journal);check_marker(staged);require(not accepted.exists(),"H29 acceptance already attempted")
        keyword="ACCEPT H29 STABLE";ranges=f"[{META_START:#x},{META_END:#x}) only"
    else:
        check_marker(journal);keyword="RESTORE H1 FROM H29";ranges=f"[{APP_START:#x},{APP_END:#x}) and [{META_START:#x},{META_END:#x})"
    print("Authorized write ranges:",ranges)
    require(input(f"Type {keyword} to authorize: ")==keyword,"Not authorized")
    if args.accept:verify_review(folder,args.port)
    work=Path(tempfile.mkdtemp(prefix="h29-accept-" if args.accept else "h29-restore-" if args.restore else "h29-retry-" if args.retry else "h29-install-",dir=folder))
    print("Local evidence:",work,flush=True)
    device=Device(args.port,work,metadata_only=args.accept or args.retry);device.verify_identity()
    if args.install:install(device,plan,journal,staged)
    elif args.retry:retry(device,plan,journal,staged,retry_marker)
    elif args.accept:
        accept(device,plan,journal,staged,accepted)
        print("Run --monitor after reboot to verify VALID; no further flash operation needed.",flush=True)
    else:restore(device,original,journal)


if __name__=="__main__":
    try:main()
    except (OSError,ValueError,TypeError,KeyError,AttributeError,RuntimeError,http.client.HTTPException,subprocess.CalledProcessError,KeyboardInterrupt) as error:
        if isinstance(error,subprocess.CalledProcessError) and error.output:print(error.output)
        raise SystemExit(f"STOP: {error}. No automatic retry, recovery or reset. If USB was used, leave connected and report.") from None
