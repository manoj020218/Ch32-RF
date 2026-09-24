[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$pioExe = Join-Path $repoRoot 'tools\ch32\python\Scripts\platformio.exe'
$firmwareBin = Join-Path $repoRoot '.pio\build\release\firmware.bin'
$env:PLATFORMIO_CORE_DIR = Join-Path $repoRoot 'tools\ch32\platformio-core'
$env:PLATFORMIO_DISABLE_PROGRESSBAR = 'true'
$env:PYTHONUTF8 = '1'
[Console]::OutputEncoding = [Text.UTF8Encoding]::new()

if (-not (Test-Path -LiteralPath $pioExe)) {
    throw 'Toolchain not found. Run scripts\setup_toolchain.ps1 first.'
}
if (-not (Test-Path -LiteralPath $firmwareBin)) {
    throw 'Firmware image not found. Run scripts\build.ps1 first.'
}

Write-Host 'Connect GND and SWDIO only as documented in docs\FLASHING.md.'
Push-Location $repoRoot
try {
    & $pioExe run --environment release --target upload
    if ($LASTEXITCODE -ne 0) { throw 'Programmer reported a flashing failure.' }
}
finally {
    Pop-Location
}
