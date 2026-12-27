param([Parameter(Mandatory=$true)][string]$ScratchDirectory)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Companion-PiperConfig.ps1')
$scratch = [IO.Path]::GetFullPath($ScratchDirectory)
if (!(Test-Path -LiteralPath $scratch -PathType Container)) { throw 'Scratch directory must exist.' }
$dir = Join-Path $scratch ([Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
$model = Join-Path $dir 'test.onnx'
$config = Join-Path $dir 'voices.json'
$encoding = New-Object Text.UTF8Encoding($false)
try {
    [IO.File]::WriteAllText($model, 'test', $encoding)
    [IO.File]::WriteAllText(($model + '.json'), '{}', $encoding)
    $hash = (Get-FileHash -LiteralPath $model -Algorithm SHA256).Hash
    [IO.File]::WriteAllText($config, ('{"pl-PL":{"name":"Test","model":"test.onnx","speed":1.1,"speaker":2,"sha256":"' + $hash + '"}}'), $encoding)
    $voices = @(Get-CompanionPiperVoices -DataDirectory $scratch -ConfigPath $config)
    if ($voices.Count -ne 1 -or $voices[0].Locale -ne 'pl-PL' -or
        $voices[0].ModelPath -ne $model -or $voices[0].Name -ne 'Test' -or
        $voices[0].Speed -ne '1.1' -or $voices[0].Speaker -ne 2) { throw 'Custom voice resolution failed.' }
    $rejected = $false
    try { Get-CompanionPiperVoices -DataDirectory $scratch -ConfigPath $config -RequireAll | Out-Null }
    catch { $rejected = $true }
    if (!$rejected) { throw 'Missing required locale was accepted.' }
    [IO.File]::WriteAllText($config, '{"pl-PL":{"name":"Test","model":"test.onnx","sha256":"bad"}}', $encoding)
    $rejected = $false
    try { Get-CompanionPiperVoices -DataDirectory $scratch -ConfigPath $config | Out-Null }
    catch { $rejected = $true }
    if (!$rejected) { throw 'Invalid hash was accepted.' }
    Write-Output 'PASS custom Piper configuration'
}
finally {
    foreach ($path in @($config, ($model + '.json'), $model)) {
        if (Test-Path -LiteralPath $path -PathType Leaf) { Remove-Item -LiteralPath $path }
    }
    if (Test-Path -LiteralPath $dir -PathType Container) { Remove-Item -LiteralPath $dir }
}
