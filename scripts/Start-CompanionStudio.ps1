$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$web = Join-Path $project 'src\Companion.Web'
. (Join-Path $PSScriptRoot 'Companion-LaunchConfig.ps1')
$env:COMPANION_STUDIO_OPERATOR_CONFIG = Get-CompanionStudioConfig -Web $web
Push-Location $web
try {
    Write-Host 'Starting Companion Studio on http://127.0.0.1:5173. Ctrl+C stops Studio.'
    npm.cmd run dev
    if ($LASTEXITCODE -ne 0) { throw 'Studio did not start or exited with an error.' }
}
finally {
    Pop-Location
    Remove-Item Env:COMPANION_STUDIO_OPERATOR_CONFIG -ErrorAction SilentlyContinue
}
