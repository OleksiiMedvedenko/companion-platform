param()
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$data = Join-Path (Split-Path -Parent $project) 'KoKo-Temp'
if ([IO.Path]::GetPathRoot($data) -ne 'D:\') { throw 'Context data must be on D:.' }
$runtime = Join-Path $data 'context-runtime'
$python = Join-Path $runtime 'Scripts\python.exe'
$temp = Join-Path $data 'context-install-tmp'
New-Item -ItemType Directory -Path $temp -Force | Out-Null
$oldTemp, $oldTmp, $oldCache = $env:TEMP, $env:TMP, $env:PIP_CACHE_DIR
try {
    $env:TEMP = $temp
    $env:TMP = $temp
    $env:PIP_CACHE_DIR = Join-Path $data 'context-pip-cache'
    if (!(Test-Path -LiteralPath $python -PathType Leaf)) {
        & py -3.12 -B -m venv $runtime
        if ($LASTEXITCODE -ne 0) { throw 'Python 3.12 virtual environment creation failed.' }
    }
    & $python -B -m pip install --no-cache-dir 'torch==2.8.0+cpu' --index-url https://download.pytorch.org/whl/cpu
    if ($LASTEXITCODE -ne 0) { throw 'PyTorch installation failed.' }
    & $python -B -m pip install --no-cache-dir -r (Join-Path $PSScriptRoot 'contextual-text\requirements.txt')
    if ($LASTEXITCODE -ne 0) { throw 'Context runtime installation failed.' }
    $manifest = @(Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'contextual-text\assets.json') | ConvertFrom-Json)
    foreach ($asset in $manifest) {
        $relative = [string]$asset.path
        if ($relative -notmatch '^(xlm-roberta-experiment|dialog-dictionaries)/[A-Za-z0-9_.-]+$') {
            throw 'Invalid asset path.'
        }
        $destination = Join-Path $data $relative
        if (!(Test-Path -LiteralPath $destination -PathType Leaf)) {
            New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
            if ($relative.StartsWith('xlm-roberta-experiment/')) {
                $name = $relative.Split('/')[1]
                $url = "https://huggingface.co/FacebookAI/xlm-roberta-base/resolve/e73636d4f797dec63c3081bb6ed5c7b0bb3f2089/$name"
            } else {
                $name = $relative.Split('/')[1]
                $folder = if ($name -like '*uk_UA*') { 'uk_UA' } elseif ($name -like '*pl_PL*') { 'pl_PL' } else { 'en' }
                $url = "https://raw.githubusercontent.com/LibreOffice/dictionaries/79195b017e6d70151337856c59e7d13d311d6630/$folder/$name"
            }
            Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $destination
        }
        $hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
        if ($hash -ne $asset.sha256) { throw "Asset hash mismatch: $relative. Review the file on D: before retrying." }
    }
    Write-Host 'Context runtime and all pinned assets verified on D:. Enabled by default with Ollama.'
} finally {
    $env:TEMP, $env:TMP, $env:PIP_CACHE_DIR = $oldTemp, $oldTmp, $oldCache
}
