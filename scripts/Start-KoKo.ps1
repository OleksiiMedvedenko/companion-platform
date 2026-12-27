param(
    [ValidateSet('fake', 'ollama')]
    [string]$AiProvider = 'ollama',
    [ValidateSet('qwen3.5:9b', 'gemma3:12b', 'aya-expanse:8b')]
    [string]$LocalModel,
    [switch]$PiperVoice,
    [string]$PiperConfig,
    [switch]$ContextualText,
    [switch]$NoContextualText,
    [switch]$Connect,
    [ValidateSet('H29', 'H212', 'H213', 'H3')]
    [string]$Firmware = 'H29',
    [ValidatePattern('^COM[1-9][0-9]*$')]
    [string]$Port = 'COM3'
)
$ErrorActionPreference = 'Stop'
if ($LocalModel -and $AiProvider -ne 'ollama') { throw 'LocalModel requires the ollama provider.' }
. (Join-Path $PSScriptRoot 'KoKo-LaunchConfig.ps1')
. (Join-Path $PSScriptRoot 'KoKo-PiperConfig.ps1')
$project = Split-Path -Parent $PSScriptRoot
$hostDir = Join-Path $project 'src\Companion.Host'
$web = Join-Path $project 'src\Companion.Web'
$config = Get-KoKoHostConfig
$operator = Get-KoKoStudioConfig -Web $web
$node = (Get-Command node.exe -CommandType Application).Source
$dotnet = (Get-Command dotnet.exe -CommandType Application).Source
if ($Connect) { $python = (Get-Command py.exe -CommandType Application).Source }
$ports = @(5080, 5081, 5173)
if ($LocalModel) { $ports += 11435 }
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
$keys = @('KOKO_DEVICE_GATEWAY_CONFIG', 'KOKO_STUDIO_OPERATOR_CONFIG', 'KOKO_HOLOS_DATA', 'KOKO_STT_DATA', 'KOKO_CONTEXT_DATA', 'KOKO_PIPER_PYTHON', 'KOKO_PIPER_MODEL_UK', 'KOKO_PIPER_MODEL_PL', 'KOKO_PIPER_MODEL_EN', 'KOKO_PIPER_NAME_UK', 'KOKO_PIPER_NAME_PL', 'KOKO_PIPER_NAME_EN',
    'KOKO_PIPER_SPEED_UK', 'KOKO_PIPER_SPEED_PL', 'KOKO_PIPER_SPEED_EN', 'KOKO_PIPER_SPEAKER_UK', 'KOKO_PIPER_SPEAKER_PL', 'KOKO_PIPER_SPEAKER_EN', 'ASPNETCORE_ENVIRONMENT', 'DOTNET_ENVIRONMENT', 'Ai__Provider',
    'Ai__Ollama__BaseUrl', 'Ai__Ollama__Model', 'OLLAMA_HOST', 'OLLAMA_MODELS', 'OLLAMA_NO_CLOUD', 'TEMP', 'TMP')
$original = @{}
foreach ($key in $keys) { $original[$key] = [Environment]::GetEnvironmentVariable($key, 'Process') }

function Restore-KoKoEnvironment {
    foreach ($key in $keys) { [Environment]::SetEnvironmentVariable($key, $original[$key], 'Process') }
}

try {
    Write-Host "Starting KoKo Host ($AiProvider) and Studio in this console. Ctrl+C stops both."
    if ($LocalModel) {
        $data = Join-Path (Split-Path -Parent $project) 'KoKo-Temp'
        if ([IO.Path]::GetPathRoot($data) -ne 'D:\') { throw 'Local model data must be on D:.' }
        $models = Join-Path $data 'ollama-models'
        $runtime = Join-Path $data 'ollama-runtime'
        if (-not (Test-Path -LiteralPath $models -PathType Container)) { throw 'Local model storage is missing on D:.' }
        New-Item -ItemType Directory -Path $runtime -Force | Out-Null
        $session = [Guid]::NewGuid().ToString('N')
        $env:OLLAMA_HOST = '127.0.0.1:11435'
        $env:OLLAMA_MODELS = $models
        $env:OLLAMA_NO_CLOUD = '1'
        $env:TEMP = $runtime
        $env:TMP = $runtime
        $ollama = Start-Process -FilePath (Get-Command ollama.exe -CommandType Application).Source -ArgumentList serve -WindowStyle Hidden -RedirectStandardError (Join-Path $runtime "$session-error.log") -RedirectStandardOutput (Join-Path $runtime "$session-out.log") -PassThru
        $children.Add($ollama)
        Restore-KoKoEnvironment
        $modelReady = $false
        $modelDeadline = [Diagnostics.Stopwatch]::StartNew()
        do {
            if ($ollama.HasExited) { throw 'Local Ollama exited. Check its D: runtime log.' }
            try {
                $tags = Invoke-RestMethod 'http://127.0.0.1:11435/api/tags' -TimeoutSec 2
                $modelReady = $LocalModel -in @($tags.models | ForEach-Object { $_.name })
            } catch { }
            if (-not $modelReady) { Start-Sleep -Milliseconds 500 }
        } until ($modelReady -or $modelDeadline.Elapsed.TotalSeconds -ge 20)
        if (-not $modelReady) { throw 'Selected local model was not found on D:.' }
        $env:Ai__Ollama__BaseUrl = 'http://127.0.0.1:11435'
        $env:Ai__Ollama__Model = $LocalModel
        Write-Host "Local model ready: $LocalModel (D: storage, cloud disabled)."
    }
    Set-KoKoHostEnvironment -Config $config -AiProvider $AiProvider
    foreach ($key in $keys | Where-Object { $_ -like 'KOKO_PIPER_*' }) {
        [Environment]::SetEnvironmentVariable($key, $null, 'Process')
    }
    $env:KOKO_HOLOS_DATA = $null
    $data = Join-Path (Split-Path -Parent $project) 'KoKo-Temp'
    Set-KoKoContextEnvironment -Data $data -AiProvider $AiProvider -Disabled:$NoContextualText -Required:$ContextualText
    $env:KOKO_STT_DATA = $null
    if ((Test-Path -LiteralPath (Join-Path $data 'stt-runtime\Scripts\python.exe') -PathType Leaf) -and
        (Test-Path -LiteralPath (Join-Path $data 'whisper-small\model.bin') -PathType Leaf)) {
        $env:KOKO_STT_DATA = $data
        Write-Host 'Local push-to-talk transcription enabled.'
    }
    $pythonVoice = Join-Path $data 'piper-voice-runtime\Scripts\python.exe'
    if (!$PiperConfig) {
        $localConfig = Join-Path $data 'piper-voices\voices.local.json'
        if (Test-Path -LiteralPath $localConfig -PathType Leaf) { $PiperConfig = $localConfig }
    }
    if ($PiperVoice -or $PiperConfig -or (Test-Path -LiteralPath $pythonVoice -PathType Leaf)) {
        if ([IO.Path]::GetPathRoot($data) -ne 'D:\') { throw 'Piper data must be on D:.' }
        if (!(Test-Path -LiteralPath $pythonVoice -PathType Leaf)) { throw 'Local Piper runtime is missing.' }
        $voices = Get-KoKoPiperVoices -DataDirectory $data -ConfigPath $PiperConfig -RequireAll:$PiperVoice
        foreach ($voice in $voices) {
            [Environment]::SetEnvironmentVariable(('KOKO_PIPER_MODEL_' + $voice.Key), $voice.ModelPath, 'Process')
            [Environment]::SetEnvironmentVariable(('KOKO_PIPER_NAME_' + $voice.Key), $voice.Name, 'Process')
            [Environment]::SetEnvironmentVariable(('KOKO_PIPER_SPEED_' + $voice.Key), $voice.Speed, 'Process')
            [Environment]::SetEnvironmentVariable(('KOKO_PIPER_SPEAKER_' + $voice.Key), [string]$voice.Speaker, 'Process')
        }
        $env:KOKO_PIPER_PYTHON = $pythonVoice
        Write-Host 'Local Piper voices enabled for installed languages.'
    }
    $holosPython = Join-Path $data 'holos-runtime312\Scripts\python.exe'
    $holosBundle = Join-Path $data 'hf-cache\hub\models--patriotyk--HolosTTS\snapshots\5d40fbaa99e55ebd3359a161bc86728ffdbd5c5f\onnx\holos_onnx.json'
    if ((Test-Path -LiteralPath $holosPython -PathType Leaf) -and
        (Test-Path -LiteralPath $holosBundle -PathType Leaf) -and
        (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'synthesize-holos.py') -PathType Leaf)) {
        $env:KOKO_HOLOS_DATA = $data
        Write-Host 'Local HolosTTS Speaker_84 enabled for Ukrainian.'
    }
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
