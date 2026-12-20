param([Parameter(Mandatory=$true)][string]$ScratchDirectory)

$ErrorActionPreference = 'Stop'
$scratch = [IO.Path]::GetFullPath($ScratchDirectory)
if (!(Test-Path -LiteralPath $scratch -PathType Container)) { throw 'Scratch directory must exist.' }
$dir = Join-Path $scratch ([Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
$entry = Join-Path $dir 'Start-KoKoAll.ps1'
$stub = Join-Path $dir 'Start-KoKo.ps1'
try {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Start-KoKoAll.ps1') -Destination $entry
    [IO.File]::WriteAllText($stub, @'
param($AiProvider, $LocalModel, [switch]$Connect, $Firmware, $Port)
[PSCustomObject]@{ Provider = $AiProvider; Model = $LocalModel; Connect = [bool]$Connect; Firmware = $Firmware; Port = $Port }
'@)
    $default = & $entry
    if ($default.Provider -ne 'ollama' -or $default.Model -ne 'qwen3.5:9b' -or $default.Connect) {
        throw 'Default launch options failed.'
    }
    $paired = & $entry -Model 'gemma3:12b' -Connect -Port COM4
    if ($paired.Model -ne 'gemma3:12b' -or !$paired.Connect -or $paired.Firmware -ne 'H213' -or $paired.Port -ne 'COM4') {
        throw 'Pairing options failed.'
    }
    $rejected = $false
    try { & $entry -Model 'unknown' | Out-Null } catch { $rejected = $true }
    if (!$rejected) { throw 'Unknown model was accepted.' }
    Write-Output 'PASS combined launcher options'
}
finally {
    foreach ($path in @($entry, $stub)) {
        if (Test-Path -LiteralPath $path -PathType Leaf) { Remove-Item -LiteralPath $path }
    }
    if (Test-Path -LiteralPath $dir -PathType Container) { Remove-Item -LiteralPath $dir }
}
