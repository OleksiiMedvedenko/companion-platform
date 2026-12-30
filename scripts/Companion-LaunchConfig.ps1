# Shared configuration for the standalone and combined Windows development launchers.
function Get-CompanionHostConfig {
    $config = Join-Path $env:USERPROFILE 'KoKoBackup\H27-private\gateway.json'
    if (-not (Test-Path -LiteralPath $config -PathType Leaf)) {
        throw 'Existing private gateway.json is required. Do not regenerate pairing automatically.'
    }
    $gateway = Get-Content -LiteralPath $config -Raw -Encoding UTF8 | ConvertFrom-Json
    if (-not (Get-NetIPAddress -AddressFamily IPv4 -ErrorAction Stop | Where-Object IPAddress -eq $gateway.deviceAddress)) {
        throw 'The previously reviewed gateway IPv4 address is not present on this PC. Review network configuration; no settings changed.'
    }
    return $config
}

# The owner allowed the automatic renewal on 2026-12-28. The previous pairing is kept.
function Update-CompanionPairing {
    param([string]$Script = (Join-Path $PSScriptRoot 'renew-pairing.py'))
    $python = Get-Command py.exe -CommandType Application -ErrorAction SilentlyContinue
    if (-not $python) { Write-Warning 'Python is missing; the pairing was not checked.'; return }
    & $python.Source -3.12 -B $Script | Out-Host
    if ($LASTEXITCODE -eq 2) { throw 'The pairing has expired and could not be renewed. See the line above.' }
    if ($LASTEXITCODE -ne 0) { Write-Warning 'The pairing was not renewed. Companion starts with the current one.' }
}

function Set-CompanionHostEnvironment {
    param([string]$Config, [string]$AiProvider)
    $env:COMPANION_DEVICE_GATEWAY_CONFIG = $Config
    $env:ASPNETCORE_ENVIRONMENT = 'Development'
    $env:DOTNET_ENVIRONMENT = 'Development'
    $env:Ai__Provider = $AiProvider
}

function Get-CompanionStudioConfig {
    param([string]$Web)
    $config = Join-Path $env:USERPROFILE 'KoKoBackup\H27-private\operator.json'
    if (-not (Test-Path -LiteralPath $config -PathType Leaf)) {
        throw 'Existing private operator.json is required. Do not regenerate pairing automatically.'
    }
    if (-not (Test-Path -LiteralPath (Join-Path $Web 'node_modules\vite\bin\vite.js') -PathType Leaf)) {
        throw 'Studio dependencies are missing; run npm ci in src/Companion.Web first.'
    }
    return $config
}

# llama.cpp keeps the attention of every layer on the GPU and only the experts of some layers in RAM. It reads the file that Ollama downloaded.
function Get-CompanionLlama {
    param([string]$Data, [string]$Model)
    $server = Join-Path $Data 'llama-runtime\b13810\llama-server.exe'
    $manifest = Join-Path $Data 'ollama-models\manifests\registry.ollama.ai\library\gemma4\26b-a4b-it-qat'
    if ($Model -ne 'gemma4:26b-a4b-it-qat' -or !(Test-Path -LiteralPath $server -PathType Leaf) -or
        !(Test-Path -LiteralPath $manifest -PathType Leaf)) { return $null }
    $layer = @((Get-Content -Raw -LiteralPath $manifest | ConvertFrom-Json).layers | Where-Object { $_.mediaType -eq 'application/vnd.ollama.image.model' })
    if ($layer.Count -ne 1 -or $layer[0].digest -notmatch '^sha256:[0-9a-f]{64}$') { return $null }
    $file = Join-Path $Data ('ollama-models\blobs\' + $layer[0].digest.Replace(':', '-'))
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { return $null }
    # 15 layers of experts in RAM leave room for speech recognition and the desktop. A full card makes replies three times slower.
    return @{ Server = $server; Arguments = @('-m', "`"$file`"", '--host', '127.0.0.1', '--port', '11435', '-c', '6144', '-np', '1',
        '-ngl', '99', '--n-cpu-moe', '15', '-fa', 'on', '-t', '8', '--no-webui', '-rea', 'off') }
}

function Set-CompanionWikiEnvironment {
    param([string]$Data, [string]$AiProvider)
    $env:COMPANION_WIKI_DATA = $null
    $wiki = Join-Path $Data 'offline-wiki'
    if ($AiProvider -eq 'ollama' -and (Test-Path -LiteralPath (Join-Path $wiki 'env\Scripts\python.exe') -PathType Leaf) -and
        (Test-Path -LiteralPath (Join-Path $wiki 'uk-mini.zim') -PathType Leaf)) {
        $env:COMPANION_WIKI_DATA = $wiki
        Write-Host 'Offline Wikipedia enabled.'
    }
}

function Set-CompanionContextEnvironment {
    param([string]$Data, [string]$AiProvider, [switch]$Disabled, [switch]$Required)
    $env:COMPANION_CONTEXT_DATA = $null
    if ($Disabled -or $AiProvider -ne 'ollama') {
        if ($Required) { throw 'ContextualText requires Ollama and cannot be disabled.' }
        return
    }
    $missing = [IO.Path]::GetPathRoot($Data) -ne 'D:\'
    foreach ($file in @('context-runtime\Scripts\python.exe', 'xlm-roberta-experiment\config.json',
            'xlm-roberta-experiment\model.safetensors', 'xlm-roberta-experiment\tokenizer.json',
            'dialog-dictionaries\uk_UA.aff', 'dialog-dictionaries\uk_UA.dic',
            'dialog-dictionaries\pl_PL.aff', 'dialog-dictionaries\pl_PL.dic',
            'dialog-dictionaries\en_US.aff', 'dialog-dictionaries\en_US.dic')) {
        if (!(Test-Path -LiteralPath (Join-Path $Data $file) -PathType Leaf)) { $missing = $true }
    }
    if ($missing) {
        $message = 'Local context files missing on D:. Run Install-CompanionContext.ps1.'
        if ($Required) { throw $message }
        Write-Warning "$message Using original text."
        return
    }
    $env:COMPANION_CONTEXT_DATA = $Data
    Write-Host 'Local contextual text processing enabled.'
}
