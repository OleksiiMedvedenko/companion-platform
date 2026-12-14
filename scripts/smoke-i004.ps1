param([string]$BaseUrl = 'http://127.0.0.1:5080')

$ErrorActionPreference = 'Stop'
$fixtures = Join-Path $PSScriptRoot '..\contracts\v1\examples'

function Assert-Condition([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
    Write-Host "PASS: $Message" -ForegroundColor Green
}

function Send-Chat([hashtable]$Body) {
    $Body.v = 1
    $Body.correlationId = [guid]::NewGuid().ToString()
    $bytes = [Text.Encoding]::UTF8.GetBytes(($Body | ConvertTo-Json -Compress))
    return Invoke-RestMethod -Method Post -Uri "$BaseUrl/api/chat" -ContentType 'application/json; charset=utf-8' -Body $bytes
}

function Send-Control([string]$Type) {
    $event = @{ v = 1; id = [guid]::NewGuid().ToString(); type = $Type; source = 'simulator'; ts = [datetime]::UtcNow.ToString('o'); correlationId = [guid]::NewGuid().ToString(); payload = @{} }
    return Invoke-RestMethod -Method Post -Uri "$BaseUrl/api/sim/events" -ContentType 'application/json' -Body ($event | ConvertTo-Json -Compress)
}

$state = Invoke-RestMethod -Uri "$BaseUrl/api/state"
Assert-Condition (-not $state.isMuted -and -not $state.isStopped) 'Host is ready for dialogue (restart if necessary)'
$previous = $null
$cases = @(@{ file = 'uk'; locale = 'uk-UA' }, @{ file = 'pl'; locale = 'pl-PL' }, @{ file = 'en'; locale = 'en-US' })
foreach ($item in $cases) {
    $fixture = Get-Content -Raw -Encoding UTF8 (Join-Path $fixtures "dialog-$($item.file).json") | ConvertFrom-Json
    $reply = Send-Chat @{ text = $fixture.text; mode = 'auto'; lastReliableLocale = $previous }
    Assert-Condition ($reply.outcome -eq 'completed' -and $reply.provider -eq 'fake' -and $reply.privacyMode -eq 'guest' -and $reply.language.locale -eq $item.locale -and $reply.language.source -eq 'detected') "Detected $($item.locale)"
    $previous = $reply.language.lastReliableLocale
}
$short = Send-Chat @{ text = 'OK'; lastReliableLocale = $previous }
Assert-Condition ($short.language.locale -eq 'en-US' -and $short.language.source -eq 'previous') 'Ambiguous text preserves previous language'
$separate = Send-Chat @{ text = 'OK' }
Assert-Condition ($separate.language.locale -eq 'uk-UA' -and $separate.language.source -eq 'default') 'No shared language history (default configuration)'
$override = Send-Chat @{ text = 'Hello, how are you?'; mode = 'polish'; tutorLocale = 'en-US'; allowHumor = $false }
Assert-Condition ($override.language.locale -eq 'pl-PL' -and $override.language.source -eq 'explicit' -and $override.emotion -eq 'neutral') 'Explicit mode overrides tutor and detection'
$tutor = Send-Chat @{ text = 'Hello, how are you?'; tutorLocale = 'uk-UA' }
Assert-Condition ($tutor.language.locale -eq 'uk-UA' -and $tutor.language.source -eq 'tutor' -and $tutor.emotion -eq 'neutral') 'Tutor target overrides detection and uses neutral tone'
try {
    $null = Send-Chat @{ text = ' ' }
    throw 'Blank input unexpectedly accepted'
} catch {
    if ($null -eq $_.Exception.Response -or [int]$_.Exception.Response.StatusCode -ne 400) { throw }
    Write-Host 'PASS: Blank input rejected' -ForegroundColor Green
}
try {
    $null = Send-Control 'control.mute'
    $muted = Send-Chat @{ text = 'Hello, how are you?' }
    Assert-Condition ($muted.outcome -eq 'suppressed' -and $null -eq $muted.text) 'Mute suppresses dialogue'
    $null = Send-Control 'control.stop'
    $null = Send-Control 'control.unmute'
    $stopped = Send-Chat @{ text = 'Hello, how are you?' }
    Assert-Condition ($stopped.outcome -eq 'suppressed' -and $null -eq $stopped.text) 'Stop takes priority over unmute'
} finally {
    $null = Send-Control 'control.unmute'
    $null = Send-Control 'control.resume'
}
$next = Send-Chat @{ text = 'Hello, how are you?' }
Assert-Condition ($next.outcome -eq 'completed') 'A fresh turn works after resume'
Write-Host 'I-004 smoke checks passed.' -ForegroundColor Green
