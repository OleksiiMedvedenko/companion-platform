param(
    [ValidateSet('fake', 'ollama')]
    [string]$AiProvider = 'ollama'
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$private = Join-Path $env:USERPROFILE 'KoKoBackup\H27-private'
$config = Join-Path $private 'gateway.json'
if (-not (Test-Path -LiteralPath $config -PathType Leaf)) {
    throw 'Existing private gateway.json is required. Do not regenerate pairing automatically.'
}
$gateway = Get-Content -LiteralPath $config -Raw -Encoding UTF8 | ConvertFrom-Json
if (-not (Get-NetIPAddress -AddressFamily IPv4 -ErrorAction Stop | Where-Object IPAddress -eq $gateway.deviceAddress)) {
    throw 'The previously reviewed gateway IPv4 address is not present on this PC. Review network configuration; no settings changed.'
}
$env:KOKO_DEVICE_GATEWAY_CONFIG = $config
$env:ASPNETCORE_ENVIRONMENT = 'Development'
$env:DOTNET_ENVIRONMENT = 'Development'
$env:Ai__Provider = $AiProvider
Push-Location $project
try {
    Write-Host "Starting KoKo Host with $AiProvider. Ctrl+C stops it. Existing scoped gateway only."
    dotnet run --project src/Companion.Host -c Release --no-restore --no-launch-profile
    if ($LASTEXITCODE -ne 0) { throw 'KoKo Host did not start or exited with an error.' }
}
finally {
    Pop-Location
}
