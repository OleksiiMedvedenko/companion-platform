$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$web = Join-Path $project 'src\Companion.Web'
. (Join-Path $PSScriptRoot 'KoKo-LaunchConfig.ps1')
$env:KOKO_STUDIO_OPERATOR_CONFIG = Get-KoKoStudioConfig -Web $web
Push-Location $web
try {
    Write-Host 'Starting Physical KoKo Studio on http://127.0.0.1:5173. Ctrl+C stops Studio.'
    npm.cmd run dev
    if ($LASTEXITCODE -ne 0) { throw 'Studio did not start or exited with an error.' }
}
finally {
    Pop-Location
    Remove-Item Env:KOKO_STUDIO_OPERATOR_CONFIG -ErrorAction SilentlyContinue
}
