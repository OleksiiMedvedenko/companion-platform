function Get-KoKoPiperVoices {
    param([string]$DataDirectory, [string]$ConfigPath, [switch]$RequireAll)

    $defaults = @(
        @{ Key='UK'; Locale='uk-UA'; Name='Oleksa'; File='uk_UA-oleksa-high'; Model='E5524D8D6B3685ABD6DAA616EDAE22C782B1EAA1541C0E5922183CF5F2D155B7'; Config='296374263AD11D2C6C187A9E4CEDF72A5B7BA3DDFC438DA5EB8BF32FDA3EDE42' },
        @{ Key='PL'; Locale='pl-PL'; Name='Darkman'; File='pl_PL-darkman-medium'; Model='CF757EE307E3A7C23D5D8F69934DEAB51683D01C1C6BE376D3E13146020F1530'; Config='1208A7D257DABA8D0A421E9F55EC8210DB009D785CD4F7E0B0C9936B3168F1A0' },
        @{ Key='EN'; Locale='en-US'; Name='Joe'; File='en_US-joe-medium'; Model='ABF4B998E34045CBD00EAF050DE2DE620F81DED6EB8B85A24B022A1C2B3F08D2'; Config='9B91A652090FFA8A49E36569AFA9ACC8EAD2B3A22A950E8E6CA11914F3E85D56' }
    )
    $custom = $null
    if ($ConfigPath) {
        if (!(Test-Path -LiteralPath $ConfigPath -PathType Leaf)) { throw 'Piper configuration file is missing.' }
        $ConfigPath = (Resolve-Path -LiteralPath $ConfigPath).Path
        $custom = Get-Content -LiteralPath $ConfigPath -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($null -eq $custom -or $custom -is [array]) { throw 'Invalid Piper configuration.' }
        foreach ($property in $custom.PSObject.Properties) {
            if ($property.Name -notin $defaults.Locale) { throw "Unsupported Piper locale: $($property.Name)" }
        }
    }

    foreach ($voice in $defaults) {
        $speed = if ($voice.Key -eq 'UK') { 1.18 } else { 1.0 }
        $speaker = -1
        if ($ConfigPath) {
            $entry = $custom.PSObject.Properties[$voice.Locale]
            if ($null -eq $entry) {
                if ($RequireAll) { throw "Missing Piper locale: $($voice.Locale)" }
                continue
            }
            $name = $entry.Value.name
            $file = $entry.Value.model
            if ($name -isnot [string] -or [string]::IsNullOrWhiteSpace($name) -or $name.Length -gt 48 -or
                $name -match '[\x00-\x1f]' -or $file -isnot [string] -or [string]::IsNullOrWhiteSpace($file)) {
                throw "Invalid Piper entry: $($voice.Locale)"
            }
            if ($file.StartsWith('\\')) { throw 'Piper models must be local files.' }
            $modelPath = [IO.Path]::GetFullPath([IO.Path]::Combine((Split-Path -Parent $ConfigPath), $file))
            if ($modelPath.StartsWith('\\') -or [IO.Path]::GetExtension($modelPath) -ne '.onnx') {
                throw 'Piper model must be a local .onnx file.'
            }
            $expectedModel = $entry.Value.sha256
            if ($expectedModel -and ($expectedModel -isnot [string] -or $expectedModel -notmatch '^[0-9a-fA-F]{64}$')) {
                throw "Invalid Piper SHA-256: $($voice.Locale)"
            }
            $expectedConfig = $null
            if ($null -ne $entry.Value.speed) {
                $value = $entry.Value.speed
                if (($value -isnot [double] -and $value -isnot [int] -and $value -isnot [long] -and $value -isnot [decimal]) -or
                    [double]::IsNaN([double]$value) -or $value -lt 0.5 -or $value -gt 2.0) {
                    throw "Piper speed must be between 0.5 and 2.0: $($voice.Locale)"
                }
                $speed = [double]$value
            }
            if ($null -ne $entry.Value.speaker) {
                $value = $entry.Value.speaker
                if (($value -isnot [int] -and $value -isnot [long]) -or $value -lt 0 -or $value -gt 10000) {
                    throw "Invalid Piper speaker ID: $($voice.Locale)"
                }
                $speaker = [int]$value
            }
        } else {
            $name = $voice.Name
            $modelPath = Join-Path $DataDirectory ('piper-voices\' + $voice.File + '\' + $voice.File + '.onnx')
            $expectedModel = $voice.Model
            $expectedConfig = $voice.Config
        }
        if (!(Test-Path -LiteralPath $modelPath -PathType Leaf) -or
            !(Test-Path -LiteralPath ($modelPath + '.json') -PathType Leaf)) {
            if ($RequireAll -or $ConfigPath) { throw "Piper model or configuration missing: $($voice.Locale)" }
            continue
        }
        if (($expectedModel -and (Get-FileHash -LiteralPath $modelPath -Algorithm SHA256).Hash -ne $expectedModel) -or
            ($expectedConfig -and (Get-FileHash -LiteralPath ($modelPath + '.json') -Algorithm SHA256).Hash -ne $expectedConfig)) {
            throw "Unexpected Piper voice hash: $($voice.Locale)"
        }
        @{ Key=$voice.Key; Locale=$voice.Locale; Name=$name; ModelPath=$modelPath
            Speed=$speed.ToString([Globalization.CultureInfo]::InvariantCulture); Speaker=$speaker }
    }
}
