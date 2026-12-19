"""Link the radio, TLS date, framing and display code using the existing Windows toolchain.
Build only. Default sketch has no radio start path; --trial stages a separate
locally gated trial with no OTA confirmation; --stable builds the reviewed
pending/valid candidate with the same deny-only flash policy.
No USB, upload, network connections, package installation or deployment.
"""
import argparse
import contextlib
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

PROJECT = Path(__file__).resolve().parents[2]
ARDUINO = PROJECT.parent.parent / "ArduinoCLI"
SCRATCH = PROJECT.parent / "KoKo-Temp"
FQBN = "esp32:esp32:m5stack_cores3:FlashSize=16M,FlashMode=dio,PSRAM=enabled,PartitionScheme=custom,EraseFlash=none"
PARTITION_HASH = "48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b"
SDK_HASH = "999f8861717c780a2668ee8977fd96b63cd60c48c807b675dac7175620dad06d"
WRAPS = """nvs_flash_init nvs_flash_init_partition nvs_flash_erase nvs_flash_erase_partition
nvs_open nvs_open_from_partition nvs_commit nvs_erase_all nvs_erase_key nvs_set_blob
nvs_set_u8 nvs_set_u32 nvs_set_i8 nvs_set_u16 nvs_set_i16 nvs_set_i32 nvs_set_i64 nvs_set_u64 nvs_set_str esp_partition_write esp_partition_write_raw esp_partition_erase_range
esp_flash_write esp_flash_erase_region esp_flash_erase_chip esp_flash_write_encrypted""".split()
ROOTS = """koko_radio_start koko_radio_stop koko_radio_has_ip koko_tls_date_review
koko_ws_link_probe koko_ws_encode_probe koko_device_codec_link_probe
koko_wss_open koko_wss_send koko_wss_poll koko_wss_close
koko_radio_reconnect koko_network_worker_start koko_network_worker_stop koko_network_pipe koko_review_start""".split()
REQUIRED_LINK = """esp_wifi_init esp_wifi_set_storage esp_wifi_start esp_wifi_connect
esp_phy_load_cal_and_init mbedtls_ssl_conf_verify mbedtls_ssl_conf_authmode mbedtls_ssl_handshake
mbedtls_ssl_set_hostname mbedtls_ssl_get_verify_result mbedtls_ssl_read mbedtls_ssl_write psa_generate_random""".split()


def read_hash(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(args, **kw):
    return subprocess.check_output([str(x) for x in args], text=True, errors="replace", stderr=subprocess.STDOUT, **kw)


@contextlib.contextmanager
def mapped_root(base):
    if os.name != "nt":
        raise RuntimeError("Run this build on the owner's existing Windows Arduino installation")
    if not any(ch.isspace() for ch in str(base)):
        yield base
        return
    # Reuse an existing mapping of exactly this parent, or create one for
    # this build only. Never remove an existing drive mapping.
    listing = run(["subst"])
    for line in listing.splitlines():
        match = re.match(r"^([A-Z]:)\\: => (.*)$", line.strip(), re.I)
        if match and os.path.normcase(os.path.normpath(match[2])) == os.path.normcase(os.path.normpath(str(base))):
            yield Path(match[1] + "\\")
            return
    import ctypes
    occupied = ctypes.windll.kernel32.GetLogicalDrives()
    if not occupied:
        raise RuntimeError("Cannot determine occupied drive letters")
    for letter in "KLMNOPQRSTUVWXYZ":
        if occupied & (1 << (ord(letter)-ord("A"))):
            continue
        drive = letter+":"
        subprocess.run(["subst", drive, str(base)], check=True)
        try:
            yield Path(drive+"\\")
        finally:
            subprocess.run(["subst", drive, "/D"], check=True)
        return
    raise RuntimeError("No unused temporary drive letter available")


def find_gcc(tools):
    for path in sorted(tools.rglob("xtensa*-g++.exe")):
        if path.parent.name=="bin" and "15.2.0_20251204" in run([path,"--version"]).splitlines()[0]:
            return path
    raise RuntimeError("Pinned Xtensa compiler missing")


def native_policy_checks(gcc, stage, repo, trial=False, stable=False, expressions=False, effects=False):
    # Compile new tests as target objects; Windows cannot execute Xtensa.
    if stable:
        names=("stable_lifecycle_test", "retry_schedule_test", "device_pump_test", "provision_packet_test")
    else:
        names=("provision_packet_test", "network_diagnostics_test") if trial else ("device_pump_test", "device_pump_probe")
    if expressions:
        names += ("expression_client_test",)
    if effects:
        names += ("studio_effects_test", "long_expression_test")
    for name in names:
        run([gcc,"-std=gnu++17","-Os","-Wall","-Wextra","-Werror","-c","-I",repo/"firmware",
             repo/"firmware/tests"/(name+".cpp"),"-o",stage/(name+".o")])
    print(f"PASS {len(names)} Xtensa test/probe objects (not executed)", flush=True)


def inspect_elf(elf, nm, objdump, report, trial=False, stable=False, expressions=False, effects=False):
    symbols=run([nm,"-C",elf])
    roots=ROOTS+(["koko_network_worker_start_stable", "koko_network_worker_quiesced"] if stable else [])
    required=["__wrap_"+name for name in WRAPS]+roots+REQUIRED_LINK
    missing=[name for name in required if not re.search(r"(?m)^[0-9a-fA-F]+ [TtWw] "+re.escape(name)+r"$",symbols)]
    if missing:
        raise RuntimeError("Missing linked symbol(s): "+", ".join(missing))
    unwrapped=[name for name in WRAPS if re.search(r"(?m)^[0-9a-fA-F]+ [TtWw] "+re.escape(name)+r"$",symbols)]
    if unwrapped:
        raise RuntimeError("Unwrapped write/NVS API in linked image: "+", ".join(unwrapped))
    lines=["H2.13 EFFECTS CANDIDATE - NOT APPROVED" if effects else "H2.12 EXPRESSIONS CANDIDATE - NOT APPROVED" if expressions else "H2.9 STABLE CANDIDATE - NOT APPROVED" if stable else "H2.8 TRIAL REVIEW - NOT APPROVED" if trial else "H2.6 LINK REVIEW - NOT DEPLOYABLE", "ELF SHA256="+read_hash(elf),
           "All candidate link roots, radio/TLS symbols and wrapper symbols present."]
    lines.extend(line for line in symbols.splitlines() if any(line.endswith(" "+name) for name in required))
    # Retain exact callers, not just symbol presence. Direct/raw alternatives
    # and same-object/indirect calls still need human review.
    disasm=run([objdump,"-d","-C",elf])
    interesting=set(WRAPS+["__wrap_"+name for name in WRAPS]+roots+REQUIRED_LINK+
                    ["esp_phy_load_cal_data_from_nvs","esp_phy_store_cal_data_to_nvs",
                     "esp_phy_erase_cal_data_in_nvs","spi_flash_write","spi_flash_erase_range",
                     "esp_ota_mark_app_valid_cancel_rollback"])
    target=re.compile(r"<("+"|".join(re.escape(x) for x in sorted(interesting))+r")(?:\+[^>]*)?>")
    caller=""
    for line in disasm.splitlines():
        function=re.match(r"^[0-9a-fA-F]+ <(.+)>:$",line)
        if function:
            caller=function[1]
        elif target.search(line):
            lines.append(caller+" | "+line.strip())
    # The GNU linker --cref map shows the library members referencing the
    # actual wrapper symbols, including PHY and PSA. Evidence, not an absolute sandbox.
    mapfile=elf.with_suffix(".map")
    mapping=mapfile.read_text(encoding="utf-8",errors="replace").splitlines()
    start=next((i for i,line in enumerate(mapping) if line=="Cross Reference Table"),None)
    if start is None: raise RuntimeError("Linker cross-reference table missing")
    for sym in ("__wrap_nvs_open","__wrap_nvs_set_blob","__wrap_nvs_set_u32",
                "__wrap_esp_partition_write","__wrap_esp_partition_erase_range"):
        for i in range(start,len(mapping)):
            if mapping[i].split()[:1]==[sym] and not mapping[i].startswith(" "):
                lines.append(mapping[i])
                j=i+1
                while j<len(mapping) and mapping[j].startswith(" "):
                    lines.append(mapping[j]);j+=1
                break
    lines.append("No claim of complete write isolation: indirect, ROM and same-object paths require review.")
    report.write_text("\n".join(lines)+"\n",encoding="utf-8")
    print("PASS full ELF linking and expected symbols; flash isolation not yet established",flush=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument("--trial", action="store_true",help="Compile actual local-consent H28 diagnostic trial. Do not flash.")
    mode.add_argument("--stable", action="store_true",help="Compile H29 pending/valid candidate. Do not flash.")
    mode.add_argument("--expressions", action="store_true",help="Compile H212 expression candidate with separate wire revision. Do not flash.")
    mode.add_argument("--effects",action="store_true",help="Compile H213 full visual effects candidate; no flash.")
    args=parser.parse_args()
    effects=args.effects
    expressions=args.expressions or effects
    trial,stable=args.trial,args.stable or expressions
    live_candidate=trial or stable
    name="KoKoH213Effects" if effects else "KoKoH212Expressions" if expressions else "KoKoH29Stable" if stable else "KoKoH28Trial" if trial else "KoKoH26LinkReview"
    stem="H213-effects" if effects else "H212-expressions" if expressions else "H29-stable" if stable else "H28-trial" if trial else "H26-link"
    SCRATCH.mkdir(exist_ok=True)
    if not ARDUINO.is_dir():
        raise RuntimeError("Existing ArduinoCLI installation missing")
    print("H2.13 EFFECTS CANDIDATE BUILD ONLY - NO USB / NO FLASH" if effects else "H2.12 EXPRESSIONS CANDIDATE BUILD ONLY - NO USB / NO FLASH" if expressions else "H2.9 STABLE CANDIDATE BUILD ONLY - NO USB / NO FLASH" if stable else "H2.8 TRIAL BUILD ONLY - NO USB / NO FLASH" if trial else "H2.6 FULL LINK ONLY - DO NOT FLASH; NO USB; RADIO NEVER STARTS",flush=True)
    with mapped_root(PROJECT.parent.parent) as base:
        repo=base/PROJECT.parent.name/PROJECT.name
        arduino=base/"ArduinoCLI"
        scratch=repo.parent/"KoKo-Temp"
        sdk=arduino/"data/packages/esp32/tools/esp32s3-libs/4.0.0"
        if read_hash(sdk/"dio_qspi/include/sdkconfig.h")!=SDK_HASH:
            raise RuntimeError("Installed DIO/QSPI SDK changed; stop")
        for lib,sha in {
            "libesp_phy.a":"e660524f87f7aa4b709caea0064d6d6ed4bae7cbd22326b3e1d27ae0a0d7277e",
            "libnvs_flash.a":"f54e3badb78dbd31ec329d9d6b01bd997b395a0731b3b9d1f2d5d42eaa165384",
            "libesp_wifi.a":"92ddad1ce1904556fea9bde8b4b70d42ba38aabc468045651a186926ee00d3f2",
            "libesp_partition.a":"d0276b70fe8460ca42412a2ab18b6a937f1d12f3b84e22519c9e3305480974b3",
            "libmbedx509.a":"8a74c9e4136ca2a5f55525eb588c33ef2a7615863456bc030b99dc4ed4b4e7c4",
        }.items():
            if read_hash(sdk/"lib"/lib)!=sha:
                raise RuntimeError("Installed archive changed: "+lib)
        env=dict(os.environ,ARDUINO_DIRECTORIES_DATA=str(arduino/"data"),
                 ARDUINO_DIRECTORIES_DOWNLOADS=str(arduino/"downloads"),
                 ARDUINO_DIRECTORIES_USER=str(arduino/"sketchbook"),
                 ARDUINO_BUILD_CACHE_PATH=str(arduino/"cache"))
        cli=[arduino/"arduino-cli.exe","--config-file",arduino/"koko-arduino-cli.yaml"]
        core=run(cli+["core","list"],env=env)
        libs=run(cli+["lib","list"],env=env)
        if not re.search(r"(?m)^esp32:esp32\s+4\.0\.0\s",core) or not re.search(r"(?m)^M5GFX\s+0\.3\.1\s",libs):
            raise RuntimeError("Expected existing ESP32 Core 4.0.0/M5GFX 0.3.1")
        gcc=find_gcc(arduino/"data/packages/esp32/tools")
        prefix=gcc.name.removesuffix("g++.exe")
        nm=gcc.with_name(prefix+"nm.exe")
        objdump=gcc.with_name(prefix+"objdump.exe")
        roots=ROOTS+(["koko_network_worker_start_stable", "koko_network_worker_quiesced"] if stable else [])
        flags=" ".join(["-Wl,--wrap="+w+" -Wl,--undefined=__wrap_"+w for w in WRAPS]+
                       ["-Wl,--undefined="+r for r in roots])
        with tempfile.TemporaryDirectory(prefix=stem.lower()+"-",dir=scratch) as tmp:
            stage=Path(tmp)
            # Do not touch the installed/deployable H1 sketch or prior builds.
            sketch=stage/name
            src=sketch/"src"
            src.mkdir(parents=True)
            (sketch/(name+".ino")).write_text("// Compile only. Deployment requires separate review and explicit approval.\n",encoding="utf-8")
            shutil.copyfile(repo/"firmware/KoKoH1/partitions.csv",sketch/"partitions.csv")
            for path in (repo/"firmware/radio-review").glob("*"):
                if path.suffix in (".hpp",".cpp") and not (live_candidate and path.name=="ReviewMain.cpp"): shutil.copyfile(path,src/path.name)
            for relative in ("KoKoH1/src","device"):
                dst=src/relative
                dst.mkdir(parents=True,exist_ok=True)
                for header in (repo/"firmware"/relative).glob("*.hpp"):
                    shutil.copyfile(header,dst/header.name)
            if expressions:
                shutil.copyfile(repo/("firmware/h2-effects/DeviceProfile.hpp" if effects else "firmware/h2-expressions/DeviceProfile.hpp"),src/"device/DeviceProfile.hpp")
            if live_candidate:
                shutil.copyfile(repo/"firmware/KoKoH1/src/OtaReview.cpp",src/"KoKoH1/src/OtaReview.cpp")
                if stable:
                    for path in (repo/"firmware/h2-stable").glob("*"):
                        if path.suffix in (".hpp",".cpp"): shutil.copyfile(path,src/path.name)
                else:
                    shutil.copyfile(repo/"firmware/h2-trial/TrialMain.cpp",src/"TrialMain.cpp")
            native_policy_checks(gcc,stage,repo,trial,stable,expressions,effects)
            build=stage/"build"
            subprocess.run([str(x) for x in cli+["compile","--clean","--fqbn",FQBN,
                "--build-property","compiler.c.elf.extra_flags="+flags,
                "--build-path",build,sketch]],env=env,check=True)
            elf=build/(name+".ino.elf")
            mapfile=build/(name+".ino.map")
            parts=build/(name+".ino.partitions.bin")
            app=build/(name+".ino.bin")
            for artifact in (elf,mapfile,parts,app):
                if not artifact.is_file(): raise RuntimeError("Missing build artifact "+str(artifact))
            if app.stat().st_size>5177344 or read_hash(parts)!=PARTITION_HASH:
                raise RuntimeError("App size or partition mismatch")
            report=stage/(stem+"-review.txt")
            inspect_elf(elf,nm,objdump,report,trial,stable,expressions,effects)
            with report.open("a",encoding="utf-8") as handle:
                handle.write(f"\nFQBN: {FQBN}\nflags: {flags}\napp bytes: {app.stat().st_size}\n"
                             f"app SHA256: {read_hash(app)}\npartitions SHA256: {read_hash(parts)}\n" +
                             (f"expression wire revision: {(repo/('contracts/device/v1-expressions-long/REVISION.sha256' if effects else 'contracts/device/v1-expressions/REVISION.sha256')).read_text(encoding='ascii').splitlines()[0]}\n" if expressions else "") +
                             f"{core}\n{libs}\n"+
                             ("Local app binary retained for separate deployment review; no bootloader/partition/merged image.\n" if live_candidate else "No bootloader, app image or partition binary retained. Never deploy ELF.\n"))
            shutil.copyfile(report,scratch/(stem+"-review.txt"))
            if live_candidate:
                output=scratch/(stem+"-app.bin")
                # Copy only the application. No generated upload offsets are trusted.
                shutil.copyfile(app,output)
                if read_hash(output)!=read_hash(app):raise RuntimeError("Retained app hash differs")
                # Actual esptool header verification, never opens a serial port.
                info=run([sys.executable,"-m","esptool","--chip","esp32s3","image-info",output])
                with report.open("a",encoding="utf-8") as handle:handle.write("\n"+info)
                shutil.copyfile(report,scratch/(stem+"-review.txt"))
            with zipfile.ZipFile(scratch/(stem+"-evidence.zip"),"w",zipfile.ZIP_DEFLATED) as package:
                for artifact in (elf,mapfile,report):
                    package.write(artifact,artifact.name)
        print(f"PASS {stem} compile; send {stem}-review.txt. No deployment approval.",flush=True)


if __name__=="__main__":
    try:
        main()
    except (OSError,ValueError,RuntimeError,subprocess.CalledProcessError) as error:
        if isinstance(error,subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}")
