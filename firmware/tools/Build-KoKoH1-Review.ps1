$ErrorActionPreference = 'Stop'
$arduino = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\..\ArduinoCLI'))
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
if ($project -match '\s') { throw 'Invoke through the K: mapping to avoid ESP32 path quoting issues.' }
$sketch = "$project\firmware\KoKoH1"
$cli = "$arduino\arduino-cli.exe"
$config = "$arduino\koko-arduino-cli.yaml"
if (!(Test-Path $cli) -or !(Test-Path $config) -or !(Test-Path "$sketch\src\H1FlashGuard.cpp")) {
    throw 'Missing K: mapping, CLI configuration or updated H1 source. Do not flash.'
}
$env:ARDUINO_DIRECTORIES_DATA = "$arduino\data"
$env:ARDUINO_DIRECTORIES_DOWNLOADS = "$arduino\downloads"
$env:ARDUINO_DIRECTORIES_USER = "$arduino\sketchbook"
$env:ARDUINO_BUILD_CACHE_PATH = "$arduino\cache"
$core = & $cli --config-file $config core list | Out-String
if ($LASTEXITCODE -ne 0 -or $core -notmatch '(?m)^esp32:esp32\s+4\.0\.0\s') { throw 'Expected ESP32 Core 4.0.0' }
$libs = & $cli --config-file $config lib list | Out-String
if ($LASTEXITCODE -ne 0 -or $libs -notmatch '(?m)^M5GFX\s+0\.3\.1\s') { throw 'Expected M5GFX 0.3.1' }
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$build = "$arduino\KoKoH1-build-RC-$stamp"
if (Test-Path $build) { throw 'Build directory already exists' }
$fqbn = 'esp32:esp32:m5stack_cores3:FlashSize=16M,FlashMode=dio,PSRAM=enabled,PartitionScheme=custom,EraseFlash=none'
$wrap = @('nvs_flash_init','nvs_flash_init_partition','esp_partition_write','esp_partition_write_raw','esp_partition_erase_range')
$flags = ($wrap | ForEach-Object { "-Wl,--wrap=$_ -Wl,--undefined=__wrap_$_" }) -join ' '
Write-Host 'WRITE-CAPABLE RC - COMPILE ONLY - NO USB - DO NOT FLASH'
& $cli --config-file $config compile --clean --fqbn $fqbn --build-property "compiler.c.elf.extra_flags=$flags" --build-path $build $sketch
if ($LASTEXITCODE -ne 0) { throw 'Build failed; send terminal output. No review archive created.' }
$app = "$build\KoKoH1.ino.bin"
$map = "$build\KoKoH1.ino.map"
$part = "$build\KoKoH1.ino.partitions.bin"
$elf = "$build\KoKoH1.ino.elf"
foreach ($f in @($app,$map,$part,$elf)) { if (!(Test-Path $f)) { throw "Missing artifact: $f" } }
if ((Get-Item $app).Length -gt 5177344) { throw 'App exceeds factory OTA slot' }
foreach ($sym in $wrap) {
    if (!(Select-String -Path $map -Pattern "^\s*0x[0-9a-fA-F]+\s+__wrap_$sym\s*$" -Quiet)) { throw "Wrapper not located in linker map: $sym" }
}
$info = & py -3.12 -m esptool --chip esp32s3 image-info $app | Out-String
if ($LASTEXITCODE -ne 0) { throw 'esptool image-info failed' }
$info | Write-Host
$parser = "$arduino\data\packages\esp32\hardware\esp32\4.0.0\tools\gen_esp32part.py"
$parts = & py -3.12 $parser $part | Out-String
if ($LASTEXITCODE -ne 0) { throw 'Partition parser failed' }
$parts | Write-Host
if ((Get-FileHash $part -Algorithm SHA256).Hash -ne '48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b') { throw 'Partition table changed' }
$report = "$build\offline-sdk.txt"
& py -3.12 -B "$PSScriptRoot\Review-ELF.py" "$elf" "$arduino\data\packages\esp32\tools" | Set-Content -Encoding UTF8 $report
if ($LASTEXITCODE -ne 0) { throw 'ELF review failed' }
$evidence = "$build\review-info.txt"
@("COMPILE ONLY - DO NOT FLASH", "FQBN: $fqbn", "Linker flags: $flags", $core, $libs, $info, $parts, (Get-FileHash $app,$elf,$map,$part -Algorithm SHA256 | Format-List | Out-String)) | Set-Content $evidence -Encoding UTF8
$zip = "$arduino\KoKoH12RC-review-$stamp.zip"
Compress-Archive -LiteralPath @($app,$elf,$map,$part,$evidence,$report) -DestinationPath $zip
Write-Host "REVIEW ARCHIVE: $zip"
Write-Host 'BUILD AND SYMBOL PRESENCE CHECK PASSED - NOT DEPLOYMENT APPROVAL'
