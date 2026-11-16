#requires -Version 5.1
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
Write-Host '=== Guitar Studio v0.3.3 - Build Windows x64 ===' -ForegroundColor Cyan
foreach ($command in @('git', 'cmake')) {
    if (-not (Get-Command $command -ErrorAction SilentlyContinue)) { throw "Nao foi encontrado: $command" }
}
cmake -S . -B build -G 'Visual Studio 17 2022' -A x64
if ($LASTEXITCODE -ne 0) { throw 'Erro ao configurar projeto (CMake).' }
cmake --build build --config Release --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Erro de compilacao. Envie o primeiro erro C++ do terminal.' }
Write-Host '[OK] Build Release concluido.' -ForegroundColor Green

$release = Join-Path $PSScriptRoot 'build\GuitarStudio_artefacts\Release'
$dest = Join-Path $release 'pads'
New-Item -ItemType Directory -Path $dest -Force | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'assets\pads\*.wav') $dest -Force
Write-Host '[OK] Samples WAV copiados para Release\pads.' -ForegroundColor Green
