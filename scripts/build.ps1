[CmdletBinding()]
param(
    [ValidateSet('release', 'debug')]
    [string]$Environment = 'release'
)

$ErrorActionPreference = 'Stop'
$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$pioExe = Join-Path $repoRoot 'tools\ch32\python\Scripts\platformio.exe'
$env:PLATFORMIO_CORE_DIR = Join-Path $repoRoot 'tools\ch32\platformio-core'
$env:PLATFORMIO_DISABLE_PROGRESSBAR = 'true'
$env:PYTHONUTF8 = '1'
[Console]::OutputEncoding = [Text.UTF8Encoding]::new()

if (-not (Test-Path -LiteralPath $pioExe)) {
    throw 'Toolchain not found. Run scripts\setup_toolchain.ps1 first.'
}

Push-Location $repoRoot
try {
    & $pioExe run --environment $Environment
    if ($LASTEXITCODE -ne 0) { throw 'Firmware build failed.' }

    $pioOutput = Join-Path $repoRoot ".pio\build\$Environment"
    $releaseOutput = if ($Environment -eq 'release') {
        Join-Path $repoRoot 'release'
    } else {
        Join-Path $repoRoot 'build\debug'
    }
    $elfFile = Join-Path $pioOutput 'firmware.elf'
    $hexFile = Join-Path $pioOutput 'firmware.hex'
    $toolBin = Join-Path $repoRoot 'tools\ch32\platformio-core\packages\toolchain-riscv\bin'
    $objcopy = Join-Path $toolBin 'riscv-wch-elf-objcopy.exe'
    $size = Join-Path $toolBin 'riscv-wch-elf-size.exe'

    & $objcopy -O ihex $elfFile $hexFile
    if ($LASTEXITCODE -ne 0) { throw 'Intel HEX generation failed.' }

    New-Item -ItemType Directory -Force -Path $releaseOutput | Out-Null
    foreach ($extension in 'bin', 'hex', 'elf') {
        $artifact = Join-Path $pioOutput "firmware.$extension"
        if (Test-Path -LiteralPath $artifact) {
            Copy-Item -Force -LiteralPath $artifact -Destination $releaseOutput
        }
    }
    $sizeReport = (& $size $elfFile | Out-String).TrimEnd()
    Set-Content -Encoding ascii -NoNewline -Value $sizeReport `
        -LiteralPath (Join-Path $releaseOutput 'size.txt')
}
finally {
    Pop-Location
}
