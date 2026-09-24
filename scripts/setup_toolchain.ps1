[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$toolsRoot = Join-Path $repoRoot 'tools\ch32'
$venvRoot = Join-Path $toolsRoot 'python'
$pioCore = Join-Path $toolsRoot 'platformio-core'
$pioExe = Join-Path $venvRoot 'Scripts\platformio.exe'
$requirements = Join-Path $toolsRoot 'requirements.txt'

if (($env:OS -ne 'Windows_NT') -or
    ([Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne
     [Runtime.InteropServices.Architecture]::X64)) {
    throw 'This pinned toolchain package is for Windows x64.'
}

if (-not (Get-Command python -ErrorAction SilentlyContinue)) {
    throw 'Python 3 is required. Install it, then rerun this script.'
}
if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    throw 'Git is required to fetch the pinned CH32 packages.'
}

if (-not (Test-Path -LiteralPath $pioExe)) {
    Write-Host 'Creating project-local Python environment...'
    & python -m venv $venvRoot
    if ($LASTEXITCODE -ne 0) { throw 'Python virtual environment creation failed.' }

}

$pythonExe = Join-Path $venvRoot 'Scripts\python.exe'
& $pythonExe -m pip install --disable-pip-version-check -r $requirements
if ($LASTEXITCODE -ne 0) { throw 'PlatformIO installation failed.' }

$env:PLATFORMIO_CORE_DIR = $pioCore
$env:PLATFORMIO_DISABLE_PROGRESSBAR = 'true'
$env:PYTHONUTF8 = '1'
[Console]::OutputEncoding = [Text.UTF8Encoding]::new()

Push-Location $repoRoot
try {
    & $pioExe settings set enable_telemetry No
    if ($LASTEXITCODE -ne 0) { throw 'PlatformIO settings initialization failed.' }

    & $pioExe pkg install --environment release
    if ($LASTEXITCODE -ne 0) { throw 'CH32 package installation failed.' }

    & $pioExe pkg list --environment release
    if ($LASTEXITCODE -ne 0) { throw 'CH32 package verification failed.' }
}
finally {
    Pop-Location
}

Write-Host 'Project-local CH32 toolchain is ready.'
