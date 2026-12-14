param([string]$BaseUrl = 'http://127.0.0.1:5080')

$ErrorActionPreference = 'Stop'

function Assert-Condition([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
    Write-Host "PASS: $Message" -ForegroundColor Green
}

function New-SimulationEvent([string]$Type, [hashtable]$Payload = @{}) {
    return @{
        v = 1
        id = [guid]::NewGuid().ToString()
        type = $Type
        source = 'simulator'
        ts = [datetime]::UtcNow.ToString('o')
        correlationId = [guid]::NewGuid().ToString()
        payload = $Payload
    }
}

function Send-SimulationEvent([hashtable]$Event) {
    return Invoke-RestMethod -Method Post -Uri "$BaseUrl/api/sim/events" `
        -ContentType 'application/json' -Body ($Event | ConvertTo-Json -Depth 5 -Compress)
}

$health = Invoke-RestMethod -Uri "$BaseUrl/health"
Assert-Condition ($health.status -eq 'ok') 'Health endpoint responds'
$state = Invoke-RestMethod -Uri "$BaseUrl/api/state"
Assert-Condition ($state.revision -eq 0 -and $state.mood -eq 50 -and $state.privacyMode -eq 'guest') 'Fresh guest state (restart the host before running)'

$touchEvent = New-SimulationEvent 'sensor.head_touch' @{ zone = 1; gesture = 'tap' }
$touch = Send-SimulationEvent $touchEvent
Assert-Condition ($touch.outcome -eq 'applied' -and $touch.state.mood -eq 58 -and $touch.reaction.animation -eq 'blush') 'Touch changes mood and produces a blush'
Assert-Condition ($touch.command.v -eq 1 -and $touch.command.ttlMs -eq 2000 -and $touch.command.correlationId -eq $touchEvent.correlationId) 'Reaction command has v1, TTL and correlation ID'
$duplicate = Send-SimulationEvent $touchEvent
Assert-Condition ($duplicate.outcome -eq 'duplicate' -and $null -eq $duplicate.command -and $duplicate.state.revision -eq $touch.state.revision) 'Duplicate does not replay a command'

$mute = Send-SimulationEvent (New-SimulationEvent 'control.mute')
Assert-Condition ($mute.outcome -eq 'applied' -and $mute.state.isMuted) 'Mute is enabled'
$login = Send-SimulationEvent (New-SimulationEvent 'desktop.login')
Assert-Condition ($login.outcome -eq 'applied' -and $login.command.payload.animation -eq 'greeting' -and $login.state.isMuted) 'Mute permits visual greeting'

$stop = Send-SimulationEvent (New-SimulationEvent 'control.stop')
Assert-Condition ($stop.state.isStopped -and $stop.state.emotion -eq 'neutral' -and $null -eq $stop.command) 'Stop latches and clears expression'
$blocked = Send-SimulationEvent (New-SimulationEvent 'sensor.head_touch' @{ zone = 1; gesture = 'tap' })
Assert-Condition ($blocked.outcome -eq 'suppressed' -and $null -eq $blocked.command -and $blocked.state.revision -eq $stop.state.revision) 'Stopped state blocks reaction and mutation'
$unmute = Send-SimulationEvent (New-SimulationEvent 'control.unmute')
Assert-Condition (-not $unmute.state.isMuted -and $unmute.state.isStopped) 'Unmute cannot override stop'
$resume = Send-SimulationEvent (New-SimulationEvent 'control.resume')
Assert-Condition (-not $resume.state.isStopped -and $resume.state.outputGeneration -gt $touch.command.outputGeneration) 'Resume opens a new output generation'
Start-Sleep -Milliseconds 2100
$next = Send-SimulationEvent (New-SimulationEvent 'sensor.head_touch' @{ zone = 2; gesture = 'tap' })
Assert-Condition ($next.outcome -eq 'applied' -and $next.command.outputGeneration -eq $resume.state.outputGeneration) 'New touch produces a command after resume'

Write-Host 'I-003 smoke checks passed.' -ForegroundColor Green
