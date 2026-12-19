$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$web = Join-Path $project 'src\Companion.Web'
$private = Join-Path $env:USERPROFILE 'KoKoBackup\H27-private\operator.json'
if (-not (Test-Path -LiteralPath $private -PathType Leaf)) {
    throw 'Existing private operator.json is required. Do not regenerate pairing automatically.'
}
if (-not (Test-Path -LiteralPath (Join-Path $web 'node_modules\vite\bin\vite.js') -PathType Leaf)) {
    throw 'Studio dependencies are missing; run npm ci in src/Companion.Web first.'
}
$env:KOKO_STUDIO_OPERATOR_CONFIG = $private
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
