#requires -Version 5.1
$ErrorActionPreference = 'Stop'
$exe = Get-ChildItem (Join-Path $PSScriptRoot 'build\GuitarStudio_artefacts\Release') -Filter '*.exe' -File | Where-Object Name -like '*Guitar*' | Select-Object -First 1
if (-not $exe) { throw 'Exe nao encontrado. Execute Compilar-GuitarStudio.ps1.' }
Start-Process -FilePath $exe.FullName
