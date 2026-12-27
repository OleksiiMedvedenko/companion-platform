# Runs the robot simulator with Companion Studio. No hardware, Wi-Fi or real settings.
# The installed voices are used, so replies can be heard on this PC.
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$simulator = Join-Path $project 'tests\DeviceSimulator'
$busy = Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue | Where-Object { $_.LocalPort -in 5080, 5081, 5173 }
if ($busy) {
    Write-Host 'Companion or another program is already running. Close its window first, then start the simulator again. Nothing was stopped.'
    exit 3
}
if (-not (Test-Path -LiteralPath (Join-Path $project 'src\Companion.Web\node_modules\vite\bin\vite.js') -PathType Leaf)) {
    Write-Host 'Companion Studio is not installed yet. Run npm ci in src\Companion.Web.'
    exit 2
}

Write-Host 'Preparing the simulator. The first start can take up to a minute.'
$log = & dotnet build $simulator -c Release --nologo -v quiet
if ($LASTEXITCODE -ne 0) {
    $log | Write-Host
    Write-Host 'The simulator could not be prepared. Details are above.'
    exit 1
}

# The simulator prints the address and the keys itself.
. (Join-Path $PSScriptRoot 'Companion-PiperConfig.ps1')
$original = @{}
Get-ChildItem Env: | Where-Object { $_.Name -like 'COMPANION_*' } | ForEach-Object { $original[$_.Name] = $_.Value }
Push-Location $project
try {
    try { Set-CompanionVoiceEnvironment -Data (Join-Path (Split-Path -Parent $project) 'KoKo-Temp') }
    catch { Write-Host "Voices are off: $($_.Exception.Message)" }
    & dotnet (Join-Path $simulator 'bin\Release\net10.0\DeviceSimulator.dll') --voices
}
finally {
    Pop-Location
    Get-ChildItem Env: | Where-Object { $_.Name -like 'COMPANION_*' } | ForEach-Object { [Environment]::SetEnvironmentVariable($_.Name, $null, 'Process') }
    foreach ($key in $original.Keys) { [Environment]::SetEnvironmentVariable($key, $original[$key], 'Process') }
}
exit $LASTEXITCODE
