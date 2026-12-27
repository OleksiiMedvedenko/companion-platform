param([Parameter(Mandatory=$true)][string]$ScratchDirectory)

$ErrorActionPreference = 'Stop'
$scratch = [IO.Path]::GetFullPath($ScratchDirectory)
if (!(Test-Path -LiteralPath $scratch -PathType Container)) { throw 'Scratch directory must exist.' }
$dir = Join-Path $scratch ([Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
$entry = Join-Path $dir 'Start-CompanionAll.ps1'
$stub = Join-Path $dir 'Start-Companion.ps1'
try {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Start-CompanionAll.ps1') -Destination $entry
    $stubSource = @"
param(`$AiProvider, `$LocalModel, [switch]`$NoContextualText, [switch]`$ContextualText, [switch]`$Connect, `$Firmware, `$Port)
[PSCustomObject]@{ Disabled = [bool]`$NoContextualText; Required = [bool]`$ContextualText; Provider = `$AiProvider; Model = `$LocalModel; Connect = [bool]`$Connect; Firmware = `$Firmware; Port = `$Port }
"@
    [IO.File]::WriteAllText($stub, $stubSource)
    $default = & $entry
    if ($default.Provider -ne 'ollama' -or $default.Model -ne 'qwen3.5:9b' -or $default.Connect) {
        throw 'Default launch options failed.'
    }
    if ($default.Disabled -or $default.Required) { throw 'Unexpected context override.' }
    if (!(& $entry -NoContextualText).Disabled) { throw 'Disable option lost.' }
    if (!(& $entry -ContextualText).Required) { throw 'Required option lost.' }
    $paired = & $entry -Model 'gemma3:12b' -Connect -Port COM4
    if ($paired.Model -ne 'gemma3:12b' -or !$paired.Connect -or $paired.Firmware -ne 'H213' -or $paired.Port -ne 'COM4') {
        throw 'Pairing options failed.'
    }
    $rejected = $false
    try { & $entry -Model 'unknown' | Out-Null } catch { $rejected = $true }
    if (!$rejected) { throw 'Unknown model was accepted.' }
    . (Join-Path $PSScriptRoot 'Companion-LaunchConfig.ps1')
    $priorData = $env:COMPANION_CONTEXT_DATA
    try {
        Set-CompanionContextEnvironment -Data $dir -AiProvider ollama
        if ($env:COMPANION_CONTEXT_DATA) { throw 'Missing runtime was enabled.' }
        Set-CompanionContextEnvironment -Data $scratch -AiProvider fake
        if ($env:COMPANION_CONTEXT_DATA) { throw 'Fake provider started context processing.' }
        Set-CompanionContextEnvironment -Data $scratch -AiProvider ollama -Disabled
        if ($env:COMPANION_CONTEXT_DATA) { throw 'Disabled context was enabled.' }
    } finally { $env:COMPANION_CONTEXT_DATA = $priorData }
    Write-Output 'PASS combined launcher options'
}
finally {
    foreach ($path in @($entry, $stub)) {
        if (Test-Path -LiteralPath $path -PathType Leaf) { Remove-Item -LiteralPath $path }
    }
    if (Test-Path -LiteralPath $dir -PathType Container) { Remove-Item -LiteralPath $dir }
}
