param([string]$StudioUrl = 'http://127.0.0.1:5173')
$ErrorActionPreference = 'Stop'

function Assert-Condition([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
    Write-Host "PASS: $Message" -ForegroundColor Green
}

function Send-Dialog([string]$Text, [string]$Mode = 'auto', $Tutor = $null, $Previous = $null, [bool]$Humor = $true) {
    $request = @{
        v = 1; correlationId = [guid]::NewGuid().ToString(); text = $Text
        mode = $Mode; tutorLocale = $Tutor; lastReliableLocale = $Previous; allowHumor = $Humor
    }
    $body = [Text.Encoding]::UTF8.GetBytes(($request | ConvertTo-Json -Compress))
    $result = Invoke-RestMethod -Method Post -Uri "$StudioUrl/api/chat" `
        -Headers @{ Origin = $StudioUrl } -ContentType 'application/json; charset=utf-8' -Body $body
    Assert-Condition ($result.correlationId -eq $request.correlationId -and $result.v -eq 1 -and $result.provider -eq 'fake' -and $result.privacyMode -eq 'guest') 'Correlated local guest reply'
    return $result
}

$before = Invoke-RestMethod -Uri "$StudioUrl/api/state"
Assert-Condition (-not $before.isMuted -and -not $before.isStopped) 'Host output enabled (resume/unmute or restart first)'
$persona = Invoke-RestMethod -Uri "$StudioUrl/api/personality" -Headers @{ Origin = $StudioUrl }
Assert-Condition ($persona.v -eq 1 -and $persona.provider -eq 'fake' -and $persona.profile.defaultLocale -in @('uk-UA','pl-PL','en-US')) 'Actual host personality available'
foreach ($trait in @('friendliness','care','humor','sarcasm','grumpiness','selfIrony','curiosity','initiative','talkativeness','playfulness')) {
    $score = $persona.profile.$trait
    if ($null -eq $score -or $score -lt 0 -or $score -gt 100) { throw "Invalid profile trait: $trait" }
}
Assert-Condition $true 'All ten personality traits present and bounded'
$en = Send-Dialog 'Hello, how are you?'
Assert-Condition ($en.outcome -eq 'completed' -and $en.language.locale -eq 'en-US' -and $en.language.source -eq 'detected') 'English detected'
$ambiguous = Send-Dialog 'OK' 'auto' $null $en.language.lastReliableLocale
Assert-Condition ($ambiguous.language.locale -eq 'en-US' -and $ambiguous.language.source -eq 'previous') 'Ambiguous text preserves reliable locale'
$pl = Send-Dialog 'Hello, how are you?' 'polish' 'uk-UA' 'en-US' $false
Assert-Condition ($pl.language.locale -eq 'pl-PL' -and $pl.language.source -eq 'explicit' -and $pl.emotion -eq 'neutral') 'Explicit Polish overrides tutor, humor off'
$uk = Send-Dialog 'Hello, how are you?' 'auto' 'uk-UA' 'en-US'
Assert-Condition ($uk.language.locale -eq 'uk-UA' -and $uk.language.source -eq 'tutor' -and $uk.emotion -eq 'neutral') 'Ukrainian tutor target, neutral reply'
$after = Invoke-RestMethod -Uri "$StudioUrl/api/state"
Assert-Condition ($after.revision -eq $before.revision -and $after.outputGeneration -eq $before.outputGeneration) 'Text dialogue does not mutate pet or output generation'
Write-Host 'I-005.5 dialogue proxy smoke checks passed.' -ForegroundColor Green
