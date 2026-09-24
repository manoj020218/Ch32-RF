[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$gcc = (Get-Command gcc -ErrorAction SilentlyContinue).Source
if (-not $gcc) {
    throw 'Host GCC is required for unit tests.'
}

$outputDir = Join-Path $repoRoot 'build\host-tests'
$testExe = Join-Path $outputDir 'firmware_tests.exe'
New-Item -ItemType Directory -Force -Path $outputDir | Out-Null

$arguments = @(
    '-std=c11', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-Wconversion',
    '-Ifirmware/include', '-Ifirmware/src', '-Ifirmware/tests',
    'firmware/src/buttons.c',
    'firmware/src/relay.c',
    'firmware/src/remote.c',
    'firmware/src/rf_decoder.c',
    'firmware/src/storage_logic.c',
    'firmware/tests/test_main.c',
    'firmware/tests/test_rf_decoder.c',
    'firmware/tests/test_button_state.c',
    'firmware/tests/test_storage_logic.c',
    'firmware/tests/test_relay_remote.c',
    '-o', $testExe
)

Push-Location $repoRoot
try {
    & $gcc @arguments
    if ($LASTEXITCODE -ne 0) { throw 'Host test compilation failed.' }
    & $testExe
    if ($LASTEXITCODE -ne 0) { throw 'Host unit tests failed.' }
}
finally {
    Pop-Location
}
