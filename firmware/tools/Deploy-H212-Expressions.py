"""Hash-pinned H212 trial install, physical review, accept and exact H29 recovery.
Separate explicit typed consent for each write. No automatic retry.
"""
import argparse
import importlib.util
import http.client
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import uuid

from H29ImagePlan import APP_START, META_START, META_END, FLASH, OtaState, require
from H212ImagePlan import APP_END

spec = importlib.util.spec_from_file_location("preflight", Path(__file__).with_name("Prepare-H212-ReadOnly.py"))
P = importlib.util.module_from_spec(spec)
spec.loader.exec_module(P)
H = P.h29_tools()
FOLDER = "H212-before-5v1xggz7"
PINS = {'mac': '7c:4f:ad:af:a7:a4',
 'flashBytes': 16777216,
 'h29LiveSha256': 'c546b0b89338b9e71a3ba7ce94f0c6f613c337ec3ca5ba948e7d25e635f45fcf',
 'h29RecoveryExtentSha256': 'daa749fa22e04e81a2af2af2167cb1349635933608d0783bf3d0587a69bb784e',
 'h29MetadataSha256': '27d37171903e36378b7298a5917998c7282bb21a270484860a7e83f41a00a214',
 'h212AppSha256': 'a3178241c6d20113b2a57352f2e0eb7ec8b3d23aef3ac58af4c1d44aaaf8f790',
 'h212ContractHash': 'cf39e9aef47d6abdab571885a8b2126b1f20e37987de3bf91a8d1fca2bcea82f',
 'h212NewFullSha256': '3027737ee562159c47e2bd305a20c08c0aed45a445b16a849e5e6acdad1ebb4c',
 'h212PendingFullSha256': '8d9e083700e63ca7a99abbe0b0ba2d8b6fa8be9ab79e12c7fdcfdfbf4d149c4c',
 'h212ValidFullSha256': 'b568d637598c80dddfd21f7be74c19c89839916c39bbe867e796a7dd9100c845',
 'appRange': [5308416, 6479872],
 'metadataRange': [57344, 61440],
 'protectedRegions': 'exact historical H29 VALID match',
 'secureBoot': 'disabled',
 'flashEncryption': 'disabled',
 'flashType': 'quad',
 'writes': 0,
 'after': 'ROM loader; no reset'}
IDENTITY = {"previous": PINS["h29LiveSha256"], "candidate": PINS["h212AppSha256"]}
POSES = ("happy", "affection", "sad", "angry", "sleepy", "surprised", "curious",
         "shy", "wink", "skeptical", "thinking", "neutral")
STATUS = re.compile(H.STATUS.pattern.replace("H29", "H212"))


def marker(folder, name):
    return folder / ("h212-" + name + ".json")


def check_marker(folder, name):
    require(json.loads(marker(folder, name).read_text(encoding="utf-8")) == IDENTITY,
            "Missing matching H212 " + name + " marker")


def recovery(folder):
    require(json.loads((folder/"manifest.json").read_text(encoding="utf-8")) == PINS, "Recovery manifest differs")
    data = (folder/"h29-live-full.bin").read_bytes()
    require(len(data) == FLASH and P.sha(data) == PINS["h29LiveSha256"], "H29 recovery full image differs")
    for name, start, end, key in (
        ("h29-ota1-reviewed-extent.bin", APP_START, APP_END, "h29RecoveryExtentSha256"),
        ("h29-otadata-sector2.bin", META_START, META_END, "h29MetadataSha256")):
        copy = (folder/name).read_bytes()
        require(copy == data[start:end] and P.sha(copy) == PINS[key], "H29 recovery copy differs")
    return data


def load(folder):
    previous = recovery(folder)
    require(json.loads((P.SCRATCH/"H212-preflight.txt").read_text(encoding="utf-8")) == PINS, "Reviewed preflight differs")
    plan, mac = P.load_plan(folder.parent, P.SCRATCH)
    require(plan.previous == previous and mac == PINS["mac"], "Previous plan differs")
    for state, key in ((OtaState.NEW,"h212NewFullSha256"), (OtaState.PENDING,"h212PendingFullSha256"),
                       (OtaState.VALID,"h212ValidFullSha256")):
        require(P.sha(plan.image(state)) == PINS[key], "Pinned full candidate image differs")
    return plan


def install(device, plan, folder):
    require(not marker(folder,"attempt").exists() and not marker(folder,"staged").exists(), "Already attempted; STOP")
    print("1/4 Verifying exact live H29 (16 MiB)...", flush=True)
    plan.verify_live(device.read(0, FLASH, "before.bin"))
    H.save_once(marker(folder,"attempt"), IDENTITY)
    expected = plan.image(OtaState.NEW)
    print("2/4 Writing reviewed H212 OTA1 extent only...", flush=True)
    device.write(APP_START, expected[APP_START:APP_END], "app.bin")
    require(device.read(APP_START, APP_END-APP_START, "app-readback.bin") == expected[APP_START:APP_END], "App readback mismatch")
    print("3/4 Selecting NEW trial in second metadata sector...", flush=True)
    device.write(META_START, expected[META_START:META_END], "metadata.bin")
    print("4/4 Verifying all 16 MiB before boot...", flush=True)
    require(device.read(0, FLASH, "staged.bin") == expected, "Full staged mismatch; DO NOT BOOT")
    H.save_once(marker(folder,"staged"), IDENTITY)
    print("PASS exact H212 staged; booting PENDING once. Do not reset.", flush=True)
    device.boot()


def restore(device, previous, folder):
    check_marker(folder,"attempt")
    require(not marker(folder,"restore-attempt").exists(), "Recovery already attempted; STOP")
    live = device.read(0, FLASH, "before-restore.bin")
    require(len(live) == FLASH, "Unexpected read length")
    for start,end in ((0,META_START),(META_END,APP_START),(APP_END,FLASH)):
        require(live[start:end] == previous[start:end], "Protected region changed; no writes")
    H.save_once(marker(folder,"restore-attempt"), IDENTITY)
    if live != previous:
        device.write(APP_START, previous[APP_START:APP_END], "restore-app.bin")
        require(device.read(APP_START,APP_END-APP_START,"restore-readback.bin")==previous[APP_START:APP_END],"Restore app mismatch")
        device.write(META_START,previous[META_START:META_END],"restore-meta.bin")
        require(device.read(0,FLASH,"restored.bin")==previous,"Recovery mismatch; DO NOT BOOT")
    print("PASS exact H29 VALID recovery; booting H29.", flush=True)
    device.boot()


def await_status(dev, predicate, seconds=15):
    end = time.monotonic()+seconds
    while time.monotonic()<end:
        line = H.read_line(dev)
        m = STATUS.fullmatch(line)
        if not m:
            if line.startswith("H212 BLOCKED"): raise ValueError(line)
            continue
        state,ota,net,error,denies,review,uptime,heap,psram = m.groups()
        require(int(denies)==0 and int(error)==0 and int(heap)>0 and int(psram)>0, "Guard or resource failure")
        info = dict(state=int(state),ota=ota,net=net,review=review,uptime=int(uptime))
        if predicate(info):
            print(line,flush=True)
            return info
    raise ValueError("Expected H212 telemetry not received")


def ready(s):
    return s["state"]==3 and s["ota"]=="PENDING" and s["net"]=="STOPPED" and s["review"]=="READY" and s["uptime"]<600000


class Operator(H.Operator):
    def call(self, action, session=None):
        require(action in ("physical-status","arm","greet","stop") or
                action in tuple("expression/"+pose for pose in POSES), "Unknown action")
        conn = http.client.HTTPConnection("127.0.0.1",5080,timeout=3)
        try:
            headers = {"Authorization":"Bearer "+self.token}
            if session:
                headers["X-Companion-Session"] = session
            conn.request("GET" if action=="physical-status" else "POST",
                         "/device/operator/"+action, headers=headers)
            response = conn.getresponse(); data = response.read(4097)
            require(len(data)<=4096 and response.status==(200 if action=="physical-status" else 202), "Operator request refused")
            return json.loads(data)
        finally: conn.close()

    def status(self):
        r = self.call("physical-status")
        s = r["status"]
        require(type(s["connected"]) is bool and type(s["armed"]) is bool and type(s["muted"]) is bool and
                type(s["touchCount"]) is int and type(r["lcdReactionsApplied"]) is int and type(r["expressionsSupported"]) is bool
                and type(r["expressionReady"]) is bool, "Invalid physical status")
        if s["connected"]: require(uuid.UUID(s["sessionId"]).int!=0,"Invalid session")
        return {**s, **{k:r[k] for k in ("lcdReactionsApplied","expressionsSupported","expressionReady","lastExpression")}}

    def await_state(self,predicate,seconds=15):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            try: s=self.status()
            except (OSError,http.client.HTTPException): time.sleep(.25);continue
            if predicate(s): return s
            time.sleep(.15)
        raise ValueError("Expected operator state not reached")


def exercise(folder,port):
    check_marker(folder,"attempt");check_marker(folder,"staged")
    require(not marker(folder,"review").exists(),"Review already recorded")
    op=Operator(folder.parent/"H27-private")
    fresh=lambda s:s["connected"] and s["expressionsSupported"] and not s["armed"] and s["muted"] and s["lastExpression"] is None
    with H.monitor(port) as dev:
        await_status(dev,lambda s:s["ota"]=="PENDING" and s["state"]==2 and s["uptime"]<600000)
        initial=op.await_state(fresh,30)
        print("Restart Host/Studio NOW (Ctrl+C then same launcher WITHOUT -Connect). Do not touch robot.",flush=True)
        s=op.await_state(lambda s:fresh(s) and s["sessionId"]!=initial["sessionId"],90)
        session=s["sessionId"]
        valid=lambda s:s["connected"] and s["expressionsSupported"] and s["sessionId"]==session
        print("PASS fresh disarmed session. Each pose appears for about 2 seconds. Watch the robot, not Studio.",flush=True)
        require(input("Press ENTER when looking at robot: ")=="","Review canceled")
        stopped=False
        try:
            op.call("arm",session)
            confirmed=[]
            for pose in POSES:
                op.await_state(lambda s:valid(s) and s["armed"] and s["expressionReady"],10)
                print("Showing "+pose.upper(),flush=True)
                op.call("expression/"+pose,session)
                op.await_state(lambda s:valid(s) and s["armed"] and s["lastExpression"]=={"pose":pose,"result":"applied"},5)
                require(input("Applied ACK. Did the physical pose look correct? Type YES: ")=="YES","Physical pose not confirmed")
                confirmed.append(pose)
            op.await_state(lambda s:valid(s) and s["armed"] and s["expressionReady"],10)
            before=op.status()
            print("Short tap and release (0.1-0.5s) NOW. Wait for next prompt.",flush=True)
            a=op.await_state(lambda s:valid(s) and s["armed"] and s["touchCount"]>before["touchCount"] and s["lcdReactionsApplied"]>before["lcdReactionsApplied"],45)
            op.await_state(lambda s:valid(s) and s["armed"] and s["expressionReady"],10)
            print("PASS LCD reaction. Tap once more NOW.",flush=True)
            b=op.await_state(lambda s:valid(s) and s["armed"] and s["touchCount"]>a["touchCount"] and s["lcdReactionsApplied"]>a["lcdReactionsApplied"],45)
            op.call("stop",session)
            op.await_state(lambda s:valid(s) and not s["armed"] and s["muted"],10)
            stopped=True
        finally:
            if not stopped:
                try:op.call("stop",session)
                except (OSError,ValueError,RuntimeError,http.client.HTTPException):print("Host Stop unavailable; hold LCD to stop locally. Do not reset.")
        require(input("Is face now neutral (blink OK)? Type YES: ")=="YES","Stop not confirmed")
        dev.reset_input_buffer()
        await_status(dev,lambda s:s["ota"]=="PENDING" and s["review"]=="HOLD_STOP")
        print("Hold LCD 2 seconds, then release NOW.",flush=True)
        dev.reset_input_buffer()
        final=await_status(dev,ready,45)
        H.save_once(marker(folder,"review"),{**IDENTITY,"poses":confirmed,"initialSession":initial["sessionId"],"session":session,
                    "touches":b["touchCount"]-before["touchCount"],"reactions":b["lcdReactionsApplied"]-before["lcdReactionsApplied"],
                    "hostStop":True,"uptime":final["uptime"]})
    print("PASS all 12 physical poses, two LCD reactions, fresh session and both Stops. PENDING stopped; do not reset. Send result immediately.")


def accept(device,plan,folder):
    check_marker(folder,"attempt");check_marker(folder,"staged")
    require(not marker(folder,"accept-attempt").exists(),"Acceptance already attempted")
    live=device.read(0,FLASH,"pending.bin")
    require(live==plan.image(OtaState.PENDING),"Not exact PENDING image; no writes")
    H.save_once(marker(folder,"accept-attempt"),IDENTITY)
    expected=plan.image(OtaState.VALID)
    device.write(META_START,expected[META_START:META_END],"valid-meta.bin")
    require(device.read(0,FLASH,"valid.bin")==expected,"Full VALID mismatch; DO NOT BOOT")
    print("PASS exact H212 VALID and protected bytes unchanged. Booting accepted image.",flush=True)
    device.boot()


def verify_review(folder,port):
    r=json.loads(marker(folder,"review").read_text(encoding="utf-8"))
    require(all(r.get(k)==v for k,v in IDENTITY.items()) and r["poses"]==list(POSES) and r["touches"]>=2 and
            r["reactions"]>=2 and r["hostStop"] is True and uuid.UUID(r["initialSession"])!=uuid.UUID(r["session"]),
            "Complete physical review required")
    with H.monitor(port) as dev:
        info=await_status(dev,ready)
        require(r["uptime"]<=info["uptime"]<600000,"Review is not current pending boot")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    mode=parser.add_mutually_exclusive_group(required=True)
    for action in ("plan","install","restore","exercise","accept","monitor"):mode.add_argument("--"+action,action="store_true")
    parser.add_argument("--port",default="COM3")
    args=parser.parse_args();require(re.fullmatch(r"COM[1-9][0-9]*",args.port),"Expected COM port")
    folder=Path.home()/"KoKoBackup"/FOLDER
    if args.monitor:
        with H.monitor(args.port) as dev:
            first=await_status(dev,lambda s:s["ota"]=="VALID")
            await_status(dev,lambda s:s["ota"]=="VALID" and s["uptime"]>first["uptime"])
        print("PASS fresh H212 VALID telemetry.");return
    previous=recovery(folder)
    plan=None if args.restore else load(folder)
    if args.plan:
        print("PASS pinned live H29 recovery and exact H212 NEW/PENDING/VALID full hashes. No USB / no writes.");return
    if args.exercise:exercise(folder,args.port);return
    if args.install:require(not marker(folder,"attempt").exists(),"Already attempted")
    else:check_marker(folder,"attempt")
    phrase="INSTALL H212 TRIAL" if args.install else "ACCEPT H212 STABLE" if args.accept else "RESTORE H29 FROM H212"
    print("Write range: [0xe000,0xf000)" if args.accept else "Write ranges: [0x510000,0x62e000) and [0xe000,0xf000)")
    require(input("Type "+phrase+" to authorize: ")==phrase,"Not authorized")
    if args.accept:verify_review(folder,args.port)
    work=Path(tempfile.mkdtemp(prefix="h212-operation-",dir=folder))
    print("Local evidence:",work,flush=True)
    device=H.Device(args.port,work,metadata_only=args.accept);device.verify_identity()
    if args.install:install(device,plan,folder)
    elif args.restore:restore(device,previous,folder)
    else:accept(device,plan,folder)


if __name__=="__main__":
    try:main()
    except (OSError,ValueError,TypeError,KeyError,AttributeError,RuntimeError,http.client.HTTPException,subprocess.CalledProcessError,KeyboardInterrupt) as error:
        if isinstance(error,subprocess.CalledProcessError) and error.output:print(error.output)
        raise SystemExit(f"STOP: {error}. No automatic retry/recovery/reset. Leave USB connected and report.") from None
