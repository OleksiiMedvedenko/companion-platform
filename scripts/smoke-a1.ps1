param(
    [ValidateSet('fake','ollama')][string]$Provider = 'ollama',
    [ValidateRange(1,10)][int]$TurnsPerLocale = 10,
    [switch]$ExpectFallback
)
$ErrorActionPreference = 'Stop'
$base = 'http://127.0.0.1:5080'
function Assert-Condition([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
    Write-Host "PASS: $Message" -ForegroundColor Green
}
$before = Invoke-RestMethod "$base/api/state"
Assert-Condition (-not $before.isMuted -and -not $before.isStopped) 'Host output enabled'
$profile = Invoke-RestMethod "$base/api/personality"
Assert-Condition ($profile.provider -eq $Provider) "Configured provider: $Provider"
# ASCII-only script source for Windows PowerShell 5.1; UTF-8 encoded fixtures below.
$fixtures = @(
    @{ mode = 'ukrainian'; locale = 'uk-UA'; text = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('0J/QvtGP0YHQvdC4INC60L7RgNC+0YLQutC+LCDRh9C+0LzRgyDQvdC10LHQviDRgdC40L3RlC4=')) },
    @{ mode = 'polish'; locale = 'pl-PL'; text = 'Dlaczego niebo jest niebieskie? Odpowiedz krotko.' },
    @{ mode = 'english'; locale = 'en-US'; text = 'Why is the sky blue? Answer briefly.' }
)
foreach ($fixture in $fixtures) {
    for ($i = 1; $i -le $TurnsPerLocale; $i++) {
        $id = [guid]::NewGuid().ToString()
        $request = @{ v=1; correlationId=$id; text=$fixture.text; mode=$fixture.mode; tutorLocale=$null; lastReliableLocale=$null; allowHumor=$false }
        $bytes = [Text.Encoding]::UTF8.GetBytes(($request | ConvertTo-Json -Compress))
        $timer = [Diagnostics.Stopwatch]::StartNew()
        $reply = Invoke-RestMethod -Uri "$base/api/chat" -Method Post -ContentType 'application/json; charset=utf-8' -Body $bytes -TimeoutSec 35
        $timer.Stop()
        Assert-Condition ($reply.v -eq 1 -and $reply.correlationId -eq $id -and $reply.provider -eq $Provider -and $reply.privacyMode -eq 'guest') 'Correlated guest reply'
        $expected = if ($ExpectFallback) { 'fallback' } else { 'completed' }
        $label = "$($fixture.locale) turn $i ($($timer.ElapsedMilliseconds) ms)"
        $failures = @()
        if ($reply.outcome -ne $expected) {
            $failures += "outcome expected=$expected actual=$($reply.outcome)"
        }
        if ($reply.language.locale -ne $fixture.locale) {
            $failures += "locale expected=$($fixture.locale) actual=$($reply.language.locale)"
        }
        if ($reply.language.source -ne 'explicit') {
            $failures += "language.source expected=explicit actual=$($reply.language.source)"
        }
        if ($reply.emotion -notin @('neutral','happy')) {
            $failures += "emotion expected=neutral/happy actual=$($reply.emotion)"
        }
        if ([string]::IsNullOrWhiteSpace($reply.text) -or $reply.text.Length -gt 600) {
            $failures += "text expected=nonblank, max 600 characters; actual length=$($reply.text.Length)"
        }
        if ($failures.Count -gt 0) {
            throw "$label : $($failures -join '; ')"
        }
        Assert-Condition ($failures.Count -eq 0) "$label : actual=$($reply.outcome), locale=$($reply.language.locale), source=$($reply.language.source), emotion=$($reply.emotion)"
        Write-Host $reply.text
    }
}
$after = Invoke-RestMethod "$base/api/state"
Assert-Condition ($before.revision -eq $after.revision -and $before.outputGeneration -eq $after.outputGeneration) 'Dialogue does not mutate pet or output generation'
Write-Host 'A1 smoke checks passed. Review language quality and timings separately.'
