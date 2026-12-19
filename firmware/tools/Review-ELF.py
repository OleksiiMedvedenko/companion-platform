"""Offline Windows evidence for H1.2 review. No device I/O, no file writes."""
from pathlib import Path
import hashlib, re, subprocess, sys

SDK = Path(sys.argv[2]) if __name__ == '__main__' else None
NAMES = ('esp_ota_ops.h','esp_partition.h','esp_flash_partitions.h','esp_app_format.h')
API = ('esp_ota_mark_app_valid_cancel_rollback','esp_ota_get_running_partition',
       'esp_ota_get_state_partition','esp_ota_check_rollback_is_possible',
       'esp_partition_find_first','esp_partition_read','esp_partition_erase_range',
       'esp_partition_write','esp_partition_write_raw','esp_partition_verify')
FUNCS = ('_ZN4koko2h111confirmOnceEv','_Z5setupv','_ZN4koko2h110inspectOtaEv','initArduino','verifyRollbackLater','rewrite_ota_seq','esp_ota_mark_app_valid_cancel_rollback',
         'esp_ota_current_ota_is_workable','esp_ota_get_state_partition','esp_ota_check_rollback_is_possible',
         '__wrap_esp_partition_erase_range','__wrap_esp_partition_write','__wrap_nvs_flash_init')

def digest(data):
    return hashlib.sha256(data).hexdigest()

def declarations(source):
    text = re.sub(r'/\*.*?\*/|//[^\n]*', ' ', source, flags=re.S)
    for name in API:
        m = re.search(r'(?m)^\s*((?:const\s+)?\w+[\s*]+%s\s*\([^;{}]*\)\s*;)'%name,text)
        if m:
            yield ' '.join(m[1].split())
    for m in re.finditer(r'typedef\s+struct[^;{}]*\{[^{}]*\}\s*(?:esp_ota_select_entry_t|esp_partition_t)\s*;',text):
        yield ' '.join(m[0].split())

def summary(text):
    blocks = re.split(r'(?m)^[0-9a-f]+ <([^>]+)>:\s*$',text)
    for name,body in zip(blocks[1::2],blocks[2::2]):
        if name.split('.')[0] in FUNCS:
            print(name)
            for line in body.splitlines():
                if name.startswith(('rewrite_ota_seq','verifyRollbackLater','__wrap_')) or re.search(r'\bcall\w*\b',line):
                    print(' '.join(line.split()))

def main():
    print('H1.2 OFFLINE ONLY / build files / no deployment approval')
    elf=Path(sys.argv[1])
    print("Review ELF SHA256",digest(elf.read_bytes()))
    sdk=SDK/'esp32s3-libs'/'4.0.0'
    config=(sdk/'dio_qspi'/'include'/'sdkconfig.h').read_text(encoding='utf-8',errors='replace')
    for line in config.splitlines():
        if re.match(r'#define CONFIG_(?:BOOTLOADER_APP_|APP_|BOOTLOADER_ANTI_).*ROLLBACK',line):
            print(line)
    for name in NAMES:
        matches=list(sdk.rglob(name))
        if not matches:
            print('MISSING',name)
        for header in matches:
            data=header.read_bytes()
            print(header.relative_to(sdk),digest(data))
            for line in declarations(data.decode('utf-8',errors='replace')):
                print(line)
    lib=sdk/'lib'/'libapp_update.a'
    if lib.exists():
        print(lib.name,digest(lib.read_bytes()))
    candidates=sorted(p for p in SDK.rglob('xtensa*-objdump.exe') if p.parent.name=='bin' and p.name in ('xtensa-esp-elf-objdump.exe','xtensa-esp32s3-elf-objdump.exe'))
    for tool in candidates:
        version=subprocess.check_output([str(tool),'--version'],text=True,errors='replace').splitlines()[0]
        if '15.2.0_20251204' not in version:
            continue
        print(tool.name,version)
        out=subprocess.check_output([str(tool),'-d',str(elf)],text=True,errors='replace')
        if '<rewrite_ota_seq>:' not in out:
            raise ValueError('Missing OTA sequence function')
        summary(out)
        print('END OF OFFLINE REPORT')
        return
    print('No matching Xtensa objdump found. Header report only.')

if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        print('STOP',error)
        sys.exit(1)
