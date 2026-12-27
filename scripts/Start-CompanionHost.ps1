param(
    [ValidateSet('fake', 'ollama')]
    [string]$AiProvider = 'ollama',
    [switch]$NoContextualText
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'Companion-LaunchConfig.ps1')
Set-CompanionHostEnvironment -Config (Get-CompanionHostConfig) -AiProvider $AiProvider
$data = Join-Path (Split-Path -Parent $project) 'KoKo-Temp'
Set-CompanionContextEnvironment -Data $data -AiProvider $AiProvider -Disabled:$NoContextualText
Push-Location $project
try {
    Write-Host "Starting Companion Host with $AiProvider. Ctrl+C stops it. Existing scoped gateway only."
    dotnet run --project src/Companion.Host -c Release --no-restore --no-launch-profile
    if ($LASTEXITCODE -ne 0) { throw 'Companion Host did not start or exited with an error.' }
}
finally {
    Pop-Location
}
