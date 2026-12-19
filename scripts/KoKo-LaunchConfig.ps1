# Shared configuration for the standalone and combined Windows development launchers.
function Get-KoKoHostConfig {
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

function Set-KoKoHostEnvironment {
    param([string]$Config, [string]$AiProvider)
    $env:KOKO_DEVICE_GATEWAY_CONFIG = $Config
    $env:ASPNETCORE_ENVIRONMENT = 'Development'
    $env:DOTNET_ENVIRONMENT = 'Development'
    $env:Ai__Provider = $AiProvider
}

function Get-KoKoStudioConfig {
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
