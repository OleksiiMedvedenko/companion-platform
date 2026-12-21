param(
    [ValidateSet('fake', 'ollama')]
    [string]$AiProvider = 'ollama',
    [switch]$NoContextualText
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'KoKo-LaunchConfig.ps1')
Set-KoKoHostEnvironment -Config (Get-KoKoHostConfig) -AiProvider $AiProvider
$data = Join-Path (Split-Path -Parent $project) 'KoKo-Temp'
Set-KoKoContextEnvironment -Data $data -AiProvider $AiProvider -Disabled:$NoContextualText
Push-Location $project
try {
    Write-Host "Starting KoKo Host with $AiProvider. Ctrl+C stops it. Existing scoped gateway only."
    dotnet run --project src/Companion.Host -c Release --no-restore --no-launch-profile
    if ($LASTEXITCODE -ne 0) { throw 'KoKo Host did not start or exited with an error.' }
}
finally {
    Pop-Location
}
