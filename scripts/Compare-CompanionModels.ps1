$ErrorActionPreference = 'Stop'
$data = 'D:\Olek\my projects\Assistant_Koko\KoKo-Temp'
$models = Join-Path $data 'ollama-models'
if (-not (Test-Path -LiteralPath $models)) { throw 'Local model storage is missing.' }
$listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 11436)
try { $listener.Start() } catch { throw 'Port 11436 is occupied. Close the earlier comparison first.' }
finally { $listener.Stop() }
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$report = Join-Path $data "model-comparison-$stamp.jsonl"
$server = $null
$keys = @('OLLAMA_HOST','OLLAMA_MODELS','OLLAMA_NO_CLOUD','TEMP','TMP','PYTHONUTF8')
$previous = @{}
foreach ($key in $keys) { $previous[$key] = [Environment]::GetEnvironmentVariable($key, 'Process') }
try {
    $env:OLLAMA_HOST = '127.0.0.1:11436'
    $env:OLLAMA_MODELS = $models
    $env:OLLAMA_NO_CLOUD = '1'
    $env:TEMP = Join-Path $data 'test-tmp'
    $env:TMP = $env:TEMP
    $env:PYTHONUTF8 = '1'
    $server = Start-Process -FilePath (Get-Command ollama.exe -CommandType Application).Source -ArgumentList 'serve' -WindowStyle Hidden -RedirectStandardOutput (Join-Path $data "comparison-$stamp-out.log") -RedirectStandardError (Join-Path $data "comparison-$stamp-err.log") -PassThru
    $ready = $false
    for ($i = 0; $i -lt 60; $i++) {
        if ($server.HasExited) { throw 'Ollama exited. Check the comparison error log on D:.' }
        try {
            $tags = Invoke-RestMethod 'http://127.0.0.1:11436/api/tags' -TimeoutSec 2
            $ready = $true
            break
        } catch { Start-Sleep -Seconds 1 }
    }
    if (-not $ready) { throw 'Local Ollama did not start.' }
    foreach ($model in @('qwen3.5:9b','gemma3:12b','aya-expanse:8b')) {
        if ($model -notin @($tags.models.name)) { throw "Model missing: $model" }
    }
    Write-Host "Running 21 local checks. Report: $report"
    & py -3.12 -B (Join-Path $PSScriptRoot 'compare-companion-models.py') $report
    if ($LASTEXITCODE -ne 0) { throw 'Comparison failed.' }
    Write-Host "Report saved: $report"
} finally {
    if ($server -and -not $server.HasExited) { Stop-Process -Id $server.Id }
    foreach ($key in $keys) { [Environment]::SetEnvironmentVariable($key, $previous[$key], 'Process') }
}
