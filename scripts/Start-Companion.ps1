param(
    [ValidateSet('fake', 'ollama')]
    [string]$AiProvider = 'ollama',
    [ValidateSet('gemma4:26b-a4b-it-qat', 'qwen3.5:9b')]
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
. (Join-Path $PSScriptRoot 'Companion-LaunchConfig.ps1')
. (Join-Path $PSScriptRoot 'Companion-PiperConfig.ps1')
$project = Split-Path -Parent $PSScriptRoot
$hostDir = Join-Path $project 'src\Companion.Host'
$web = Join-Path $project 'src\Companion.Web'
$node = (Get-Command node.exe -CommandType Application).Source
$dotnet = (Get-Command dotnet.exe -CommandType Application).Source
if ($Connect) { $python = (Get-Command py.exe -CommandType Application).Source }
$ports = @(5080, 5081, 5173)
if ($LocalModel) { $ports += 11435 }
if (Get-NetTCPConnection -State Listen | Where-Object { $_.LocalPort -in $ports }) {
    throw 'Companion ports are already in use. Stop the old Host/Studio yourself; no existing process was stopped.'
}
# Only now: a running Host still uses the current pairing.
Update-CompanionPairing
$config = Get-CompanionHostConfig
$operator = Get-CompanionStudioConfig -Web $web

# Build in the normal output location. The existing scoped firewall rule
# names this apphost executable; do not replace it with dotnet.exe as listener.
& $dotnet build (Join-Path $hostDir 'Companion.Host.csproj') -c Release --no-restore
if ($LASTEXITCODE -ne 0) { throw 'Companion Host build failed.' }
$hostExe = Join-Path $hostDir 'bin\Release\net10.0\Companion.Host.exe'
if (-not (Test-Path -LiteralPath $hostExe -PathType Leaf)) {
    throw 'Expected Companion.Host.exe not found.'
}

$warming = $null
$warmClient = $null
$children = New-Object 'System.Collections.Generic.List[System.Diagnostics.Process]'
$keys = @('COMPANION_DEVICE_GATEWAY_CONFIG', 'COMPANION_STUDIO_OPERATOR_CONFIG', 'COMPANION_HOLOS_DATA', 'COMPANION_STT_DATA', 'COMPANION_CONTEXT_DATA', 'COMPANION_WIKI_DATA', 'COMPANION_PIPER_PYTHON', 'COMPANION_PIPER_MODEL_UK', 'COMPANION_PIPER_MODEL_PL', 'COMPANION_PIPER_MODEL_EN', 'COMPANION_PIPER_NAME_UK', 'COMPANION_PIPER_NAME_PL', 'COMPANION_PIPER_NAME_EN',
    'COMPANION_PIPER_SPEED_UK', 'COMPANION_PIPER_SPEED_PL', 'COMPANION_PIPER_SPEED_EN', 'COMPANION_PIPER_SPEAKER_UK', 'COMPANION_PIPER_SPEAKER_PL', 'COMPANION_PIPER_SPEAKER_EN', 'ASPNETCORE_ENVIRONMENT', 'DOTNET_ENVIRONMENT', 'Ai__Provider',
    'Ai__Ollama__BaseUrl', 'Ai__Ollama__Model', 'Ai__Ollama__GpuLayers', 'Ai__Ollama__LlamaServer', 'Ai__Ollama__ApiKey', 'LLAMA_API_KEY', 'OLLAMA_HOST', 'OLLAMA_MODELS', 'OLLAMA_NO_CLOUD', 'TEMP', 'TMP')
$original = @{}
foreach ($key in $keys) { $original[$key] = [Environment]::GetEnvironmentVariable($key, 'Process') }

function Restore-CompanionEnvironment {
    foreach ($key in $keys) { [Environment]::SetEnvironmentVariable($key, $original[$key], 'Process') }
}

try {
    Write-Host "Starting Companion Host ($AiProvider) and Studio in this console. Ctrl+C stops both."
    if ($LocalModel) {
        $data = Join-Path (Split-Path -Parent $project) 'KoKo-Temp'
        if ([IO.Path]::GetPathRoot($data) -ne 'D:\') { throw 'Local model data must be on D:.' }
        $models = Join-Path $data 'ollama-models'
        $runtime = Join-Path $data 'ollama-runtime'
        if (-not (Test-Path -LiteralPath $models -PathType Container)) { throw 'Local model storage is missing on D:.' }
        New-Item -ItemType Directory -Path $runtime -Force | Out-Null
        $session = [Guid]::NewGuid().ToString('N')
        $env:Ai__Ollama__LlamaServer = $null
        $env:Ai__Ollama__ApiKey = $null
        $llama = Get-CompanionLlama -Data $data -Model $LocalModel
        if ($llama) {
            # The key keeps web pages in the browser away from the model.
            $llamaKey = [Guid]::NewGuid().ToString('N')
            $env:LLAMA_API_KEY = $llamaKey
            $modelServer = Start-Process -FilePath $llama.Server -ArgumentList $llama.Arguments -WindowStyle Hidden -RedirectStandardError (Join-Path $runtime "$session-llama-error.log") -RedirectStandardOutput (Join-Path $runtime "$session-llama-out.log") -PassThru
            $children.Add($modelServer)
            Restore-CompanionEnvironment
            Start-Sleep -Seconds 1
            if ($modelServer.HasExited) { throw 'The local model server exited. Check its D: runtime log.' }
            $env:Ai__Ollama__LlamaServer = 'true'
            $env:Ai__Ollama__ApiKey = $llamaKey
            $env:Ai__Ollama__BaseUrl = 'http://127.0.0.1:11435'
            $env:Ai__Ollama__Model = $LocalModel
            Write-Host "Local model: $LocalModel through llama.cpp (D: storage, no cloud). It loads in about half a minute."
        } else {
        $env:OLLAMA_HOST = '127.0.0.1:11435'
        $env:OLLAMA_MODELS = $models
        $env:OLLAMA_NO_CLOUD = '1'
        $env:TEMP = $runtime
        $env:TMP = $runtime
        $ollama = Start-Process -FilePath (Get-Command ollama.exe -CommandType Application).Source -ArgumentList serve -WindowStyle Hidden -RedirectStandardError (Join-Path $runtime "$session-error.log") -RedirectStandardOutput (Join-Path $runtime "$session-out.log") -PassThru
        $children.Add($ollama)
        Restore-CompanionEnvironment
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
        # This model is larger than the 12 GB of the graphics card. A fixed share is faster than a full card and leaves room for the voice.
        $modelOptions = @{ num_ctx = 4096 }
        if ($LocalModel -eq 'gemma4:26b-a4b-it-qat') {
            $env:Ai__Ollama__GpuLayers = '18'
            $modelOptions.num_gpu = 18
        }
        Write-Host "Local model found: $LocalModel (D: storage, cloud disabled)."
        # Loading takes about half a minute, longer than one reply may take. Start it now, with the options of the Host, or it loads twice.
        Add-Type -AssemblyName System.Net.Http
        $warmClient = New-Object System.Net.Http.HttpClient
        $warmClient.Timeout = [TimeSpan]::FromMinutes(3)
        $warmBody = @{ model = $LocalModel; keep_alive = '30m'; options = $modelOptions } | ConvertTo-Json
        $warmContent = New-Object System.Net.Http.StringContent($warmBody, [Text.Encoding]::UTF8, 'application/json')
        $warming = $warmClient.PostAsync('http://127.0.0.1:11435/api/generate', $warmContent)
        }
    }
    Set-CompanionHostEnvironment -Config $config -AiProvider $AiProvider
    $data = Join-Path (Split-Path -Parent $project) 'KoKo-Temp'
    Set-CompanionContextEnvironment -Data $data -AiProvider $AiProvider -Disabled:$NoContextualText -Required:$ContextualText
    $env:COMPANION_STT_DATA = $null
    if ((Test-Path -LiteralPath (Join-Path $data 'stt-runtime\Scripts\python.exe') -PathType Leaf) -and
        (Test-Path -LiteralPath (Join-Path $data 'whisper-small\model.bin') -PathType Leaf)) {
        $env:COMPANION_STT_DATA = $data
        Write-Host 'Local push-to-talk transcription enabled.'
    }
    Set-CompanionWikiEnvironment -Data $data -AiProvider $AiProvider
    Set-CompanionVoiceEnvironment -Data $data -ConfigPath $PiperConfig -Required:$PiperVoice
    $backend = Start-Process -FilePath $hostExe -WorkingDirectory $hostDir -NoNewWindow -PassThru
    $children.Add($backend)
    Restore-CompanionEnvironment
    $env:COMPANION_STUDIO_OPERATOR_CONFIG = $operator
    $studio = Start-Process -FilePath $node -ArgumentList 'node_modules/vite/bin/vite.js' -WorkingDirectory $web -NoNewWindow -PassThru
    $children.Add($studio)
    Restore-CompanionEnvironment

    # Readiness is scoped to the children we actually launched, not merely
    # a successful connection to some other existing server.
    $deadline = [Diagnostics.Stopwatch]::StartNew()
    do {
        if ($backend.HasExited -or $studio.HasExited) { throw 'Companion process exited during startup; check the logs above.' }
        $listeners = @(Get-NetTCPConnection -State Listen)
        $hostPorts = @($listeners | Where-Object OwningProcess -eq $backend.Id | Select-Object -ExpandProperty LocalPort)
        $studioPorts = @($listeners | Where-Object OwningProcess -eq $studio.Id | Select-Object -ExpandProperty LocalPort)
        $ready = (5080 -in $hostPorts) -and (5081 -in $hostPorts) -and (5173 -in $studioPorts)
        if (-not $ready) { Start-Sleep -Milliseconds 500 }
    } until ($ready -or $deadline.Elapsed.TotalSeconds -ge 30)
    if (-not $ready) { throw 'Companion listeners were not ready in 30 seconds; check the logs above.' }

    Write-Host 'READY: http://127.0.0.1:5173  |  Ctrl+C stops Host and Studio.'
    if ($Connect) {
        # Explicit cold-boot pairing only. Existing DPAPI profile and LCD grant.
        & $python -3.12 -B (Join-Path $PSScriptRoot 'connect-companion.py') --port $Port --revision $Firmware
        if ($LASTEXITCODE -ne 0) { throw 'Companion pairing did not complete.' }
    }
    if ($warming) { Write-Host 'Loading the AI model. The conversation is ready when this window says so.' }
    while (-not $backend.HasExited -and -not $studio.HasExited) {
        if ($warming -and $warming.IsCompleted) {
            if ($warming.Status -eq 'RanToCompletion' -and $warming.Result.IsSuccessStatusCode) { Write-Host 'AI model loaded. You can talk now.' }
            else { Write-Warning 'The AI model did not load. The first reply may fail.' }
            $warming = $null
        }
        Start-Sleep -Milliseconds 250
    }
    throw 'A Companion process exited. Stopping the other owned process.'
}
finally {
    if ($warmClient) { $warmClient.Dispose() }
    Restore-CompanionEnvironment
    # Both direct console children receive console Ctrl+C. Allow a short
    # graceful exit, then stop only the owned processes, never other listeners.
    foreach ($child in $children) {
        try {
            if (-not $child.HasExited -and -not $child.WaitForExit(3000)) {
                Stop-Process -InputObject $child -Force -ErrorAction Stop
            }
        }
        catch { Write-Warning "Could not stop an owned Companion process. Check its console output and process state." }
        finally { $child.Dispose() }
    }
}
