# Runs the robot simulator with Studio. No hardware, Wi-Fi or real KoKo settings.
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$simulator = Join-Path $project 'tests\DeviceSimulator'
$busy = Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue | Where-Object { $_.LocalPort -in 5080, 5081, 5173 }
if ($busy) {
    Write-Host 'KoKo або інша програма вже працює. Спершу закрий її вікно, потім запусти симулятор знову. Я нічого не зупиняв.'
    exit 3
}
if (-not (Test-Path -LiteralPath (Join-Path $project 'src\Companion.Web\node_modules\vite\bin\vite.js') -PathType Leaf)) {
    Write-Host 'Studio ще не встановлена. Виконай npm ci у папці src\Companion.Web.'
    exit 2
}

Write-Host 'Готую симулятор. Перший запуск може тривати до хвилини.'
$log = & dotnet build $simulator -c Release --nologo -v quiet
if ($LASTEXITCODE -ne 0) {
    $log | Write-Host
    Write-Host 'Не вдалося підготувати симулятор. Деталі вище.'
    exit 1
}

Write-Host @'

СИМУЛЯТОР KoKo. Справжній робот не бере участі.

1. Відкрий у браузері:  http://127.0.0.1:5173/#tests
2. Не закривай це вікно. Клавіші працюють тут:

   1, 2, 3   торкнутися голови
   S         наступне фото йтиме повільно
   F         на наступному фото камера зламається
   R         на наступному фото камера заблокується, допоможе лише перезапуск
   D         на наступному фото обірветься зв'язок
   L         наступна відповідь загубиться
   N         скасувати вибраний збій
   Q         завершити й прибрати тимчасові дані

Нижче симулятор пише англійською, що він робить.
'@
Push-Location $project
try { & dotnet (Join-Path $simulator 'bin\Release\net10.0\DeviceSimulator.dll') }
finally { Pop-Location }
exit $LASTEXITCODE
