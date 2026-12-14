param(
    [string]$StudioUrl = 'http://127.0.0.1:5173',
    [string]$HostUrl = 'http://127.0.0.1:5080'
)
$ErrorActionPreference = 'Stop'

function Assert-Condition([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
    Write-Host "PASS: $Message" -ForegroundColor Green
}

function Send-Event([string]$Type, [hashtable]$Payload = @{}) {
    $event = @{
        v = 1; id = [guid]::NewGuid().ToString(); type = $Type
        source = 'simulator'; ts = [datetime]::UtcNow.ToString('o')
        correlationId = [guid]::NewGuid().ToString(); payload = $Payload
    }
    $result = Invoke-RestMethod -Method Post -Uri "$StudioUrl/api/sim/events" `
        -Headers @{ Origin = $StudioUrl } -ContentType 'application/json' `
        -Body ($event | ConvertTo-Json -Depth 5 -Compress)
    Assert-Condition ($result.eventId -eq $event.id -and $result.correlationId -eq $event.correlationId) 'Response IDs match request'
    return $result
}

$before = Invoke-RestMethod -Uri "$StudioUrl/api/state"
Assert-Condition ($before.revision -eq 0 -and $before.mood -eq 50) 'Fresh host state via Studio proxy (restart host first)'
$touch = Send-Event 'sensor.head_touch' @{ zone = 2; gesture = 'tap' }
Assert-Condition ($touch.state.mood -eq 58 -and $touch.command.payload.animation -eq 'blush') 'Studio origin can send a touch'
$mute = Send-Event 'control.mute'
Assert-Condition ($mute.state.isMuted) 'Mute is applied'
$login = Send-Event 'desktop.login'
Assert-Condition ($login.command.payload.animation -eq 'greeting' -and $login.state.isMuted) 'Mute allows visual greeting'
$stop = Send-Event 'control.stop'
Assert-Condition ($stop.state.isStopped -and $stop.state.outputGeneration -gt $touch.command.outputGeneration) 'Stop invalidates previous commands'
$blocked = Send-Event 'sensor.head_touch' @{ zone = 1; gesture = 'tap' }
Assert-Condition ($blocked.outcome -eq 'suppressed' -and $null -eq $blocked.command) 'Stopped state suppresses events'
$resume = Send-Event 'control.resume'
Assert-Condition (-not $resume.state.isStopped -and $resume.state.outputGeneration -gt $stop.state.outputGeneration) 'Resume opens a new generation'
$null = Send-Event 'control.unmute'
$rejected = $false
try {
    $null = Invoke-WebRequest -UseBasicParsing -Uri "$HostUrl/api/state" -Headers @{ Origin = 'https://example.com' }
} catch {
    if ($_.Exception.Response -and [int]$_.Exception.Response.StatusCode -eq 403) { $rejected = $true }
    else { throw }
}
Assert-Condition $rejected 'Unknown origin is forbidden'
Write-Host 'I-005.4 proxy smoke checks passed. Restart the host before manual UI testing.' -ForegroundColor Green
