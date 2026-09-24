[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$pioExe = Join-Path $repoRoot 'tools\ch32\python\Scripts\platformio.exe'
$env:PLATFORMIO_CORE_DIR = Join-Path $repoRoot 'tools\ch32\platformio-core'
$env:PYTHONUTF8 = '1'
[Console]::OutputEncoding = [Text.UTF8Encoding]::new()

if (-not (Test-Path -LiteralPath $pioExe)) {
    Write-Host 'Nothing to clean; the local toolchain is not installed.'
    exit 0
}

Push-Location $repoRoot
try {
    & $pioExe run --environment release --target clean
    if ($LASTEXITCODE -ne 0) { throw 'Build clean failed.' }
}
finally {
    Pop-Location
}
