param(
    [ValidateSet('fake', 'ollama')]
    [string]$AiProvider = 'ollama',
    [switch]$Connect,
    [ValidateSet('H29', 'H212', 'H213')]
    [string]$Firmware = 'H29',
    [ValidatePattern('^COM[1-9][0-9]*$')]
    [string]$Port = 'COM3'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'KoKo-LaunchConfig.ps1')
$project = Split-Path -Parent $PSScriptRoot
$hostDir = Join-Path $project 'src\Companion.Host'
$web = Join-Path $project 'src\Companion.Web'
$config = Get-KoKoHostConfig
$operator = Get-KoKoStudioConfig -Web $web
$node = (Get-Command node.exe -CommandType Application).Source
$dotnet = (Get-Command dotnet.exe -CommandType Application).Source
if ($Connect) { $python = (Get-Command py.exe -CommandType Application).Source }
$ports = @(5080, 5081, 5173)
if (Get-NetTCPConnection -State Listen | Where-Object { $_.LocalPort -in $ports }) {
    throw 'KoKo ports are already in use. Stop the old Host/Studio yourself; no existing process was stopped.'
}

# Build in the normal output location. The existing scoped firewall rule
# names this apphost executable; do not replace it with dotnet.exe as listener.
& $dotnet build (Join-Path $hostDir 'Companion.Host.csproj') -c Release --no-restore
if ($LASTEXITCODE -ne 0) { throw 'KoKo Host build failed.' }
$hostExe = Join-Path $hostDir 'bin\Release\net10.0\Companion.Host.exe'
if (-not (Test-Path -LiteralPath $hostExe -PathType Leaf)) {
    throw 'Expected Companion.Host.exe not found.'
}

$children = New-Object 'System.Collections.Generic.List[System.Diagnostics.Process]'
$keys = @('KOKO_DEVICE_GATEWAY_CONFIG', 'KOKO_STUDIO_OPERATOR_CONFIG', 'ASPNETCORE_ENVIRONMENT', 'DOTNET_ENVIRONMENT', 'Ai__Provider')
$original = @{}
foreach ($key in $keys) { $original[$key] = [Environment]::GetEnvironmentVariable($key, 'Process') }

function Restore-KoKoEnvironment {
    foreach ($key in $keys) { [Environment]::SetEnvironmentVariable($key, $original[$key], 'Process') }
}

try {
    Write-Host "Starting KoKo Host ($AiProvider) and Studio in this console. Ctrl+C stops both."
    Set-KoKoHostEnvironment -Config $config -AiProvider $AiProvider
    $backend = Start-Process -FilePath $hostExe -WorkingDirectory $hostDir -NoNewWindow -PassThru
    $children.Add($backend)
    Restore-KoKoEnvironment
    $env:KOKO_STUDIO_OPERATOR_CONFIG = $operator
    $studio = Start-Process -FilePath $node -ArgumentList 'node_modules/vite/bin/vite.js' -WorkingDirectory $web -NoNewWindow -PassThru
    $children.Add($studio)
    Restore-KoKoEnvironment

    # Readiness is scoped to the children we actually launched, not merely
    # a successful connection to some other existing server.
    $deadline = [Diagnostics.Stopwatch]::StartNew()
    do {
        if ($backend.HasExited -or $studio.HasExited) { throw 'KoKo process exited during startup; check the logs above.' }
        $listeners = @(Get-NetTCPConnection -State Listen)
        $hostPorts = @($listeners | Where-Object OwningProcess -eq $backend.Id | Select-Object -ExpandProperty LocalPort)
        $studioPorts = @($listeners | Where-Object OwningProcess -eq $studio.Id | Select-Object -ExpandProperty LocalPort)
        $ready = (5080 -in $hostPorts) -and (5081 -in $hostPorts) -and (5173 -in $studioPorts)
        if (-not $ready) { Start-Sleep -Milliseconds 500 }
    } until ($ready -or $deadline.Elapsed.TotalSeconds -ge 30)
    if (-not $ready) { throw 'KoKo listeners were not ready in 30 seconds; check the logs above.' }

    Write-Host 'READY: http://127.0.0.1:5173  |  Ctrl+C stops Host and Studio.'
    if ($Connect) {
        # Explicit cold-boot pairing only. Existing DPAPI profile and LCD grant.
        & $python -3.12 -B (Join-Path $PSScriptRoot 'connect-koko.py') --port $Port --revision $Firmware
        if ($LASTEXITCODE -ne 0) { throw 'KoKo pairing did not complete.' }
    }
    while (-not $backend.HasExited -and -not $studio.HasExited) { Start-Sleep -Milliseconds 250 }
    throw 'A KoKo process exited. Stopping the other owned process.'
}
finally {
    Restore-KoKoEnvironment
    # Both direct console children receive console Ctrl+C. Allow a short
    # graceful exit, then stop only the owned processes, never other listeners.
    foreach ($child in $children) {
        try {
            if (-not $child.HasExited -and -not $child.WaitForExit(3000)) {
                Stop-Process -InputObject $child -Force -ErrorAction Stop
            }
        }
        catch { Write-Warning "Could not stop an owned KoKo process. Check its console output and process state." }
        finally { $child.Dispose() }
    }
}
