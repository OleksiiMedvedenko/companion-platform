param(
    [ValidateSet('qwen3.5:9b', 'gemma3:12b', 'aya-expanse:8b')]
    [string]$Model = 'qwen3.5:9b',
    [switch]$ContextualText,
    [switch]$NoContextualText,
    [switch]$Connect,
    [ValidatePattern('^COM[1-9][0-9]*$')]
    [string]$Port = 'COM3'
)

$ErrorActionPreference = 'Stop'
$launcher = Join-Path $PSScriptRoot 'Start-Companion.ps1'
$options = @{ AiProvider = 'ollama'; LocalModel = $Model }
if ($ContextualText -and $NoContextualText) { throw 'Conflicting context options.' }
if ($ContextualText) { $options.ContextualText = $true }
if ($NoContextualText) { $options.NoContextualText = $true }
if ($Connect) {
    $options.Connect = $true
    $options.Firmware = 'H213'
    $options.Port = $Port
}

# The existing launcher owns the local Ollama, Host and Studio processes.
& $launcher @options
