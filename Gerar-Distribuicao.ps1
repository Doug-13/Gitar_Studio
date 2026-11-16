#requires -Version 5.1
param([switch]$NaoCompilar)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
if (-not $NaoCompilar) { & (Join-Path $PSScriptRoot 'Compilar-GuitarStudio.ps1') }
$release = Join-Path $PSScriptRoot 'build\GuitarStudio_artefacts\Release'
if (-not (Test-Path $release)) { throw 'Release ausente; compile primeiro.' }
$exe = Get-ChildItem $release -File -Filter '*.exe' | Where-Object Name -like '*Guitar*' | Select-Object -First 1
if (-not $exe) { throw 'Guitar Studio.exe nao encontrado na pasta Release.' }
$dist = Join-Path $PSScriptRoot 'dist'
$folder = Join-Path $dist 'GuitarStudio-v0.3.3-Windows-x64'
$zip = "$folder.zip"
New-Item -ItemType Directory -Path $dist -Force | Out-Null
if (Test-Path $folder) { Remove-Item $folder -Recurse -Force }
if (Test-Path $zip) { Remove-Item $zip -Force }
New-Item -ItemType Directory -Path $folder -Force | Out-Null
Copy-Item $exe.FullName (Join-Path $folder 'GuitarStudio.exe')
Copy-Item (Join-Path $PSScriptRoot 'assets\pads') (Join-Path $folder 'pads') -Recurse -Force
@'
GUITAR STUDIO v0.3.3 - WINDOWS x64

Extraia o ZIP inteiro, abra GuitarStudio.exe, ajuste os dispositivos de audio.
Use fones de ouvido, comece com Master baixo e tome cuidado com microfonia.
Os presets sao salvos no perfil do usuario em AppData\Roaming\GuitarStudio\Presets.
Para gravar uma segunda pista, grave a primeira, pressione STOP e depois GRAVAR PISTA 2.
O WAV da mixagem e salvo na pasta Documentos do usuario.
Role a tela com a roda do mouse ou com a barra lateral para acessar AMBIENT PAD.
Selecione tom e escala, clique em LIGAR AUDIO e depois PLAY PAD.
A gravacao da pista ativa inclui o sinal da guitarra com efeitos e o PAD.

Software em fase de teste. Valide dispositivos, ruido, latencia e gravacao antes da entrega.
Simulacao de caixa por filtros: nao carrega impulsos IR reais nesta versao.
Dependendo do Windows pode ser necessario instalar Visual C++ Redistributable x64.
Verifique as obrigacoes de licenca do JUCE para uso e distribuicao comercial.
'@ | Set-Content (Join-Path $folder 'LEIA-ME.txt') -Encoding UTF8
(Get-FileHash (Join-Path $folder 'GuitarStudio.exe') -Algorithm SHA256).Hash | Set-Content (Join-Path $folder 'SHA256.txt')
Compress-Archive -Path $folder -DestinationPath $zip -CompressionLevel Optimal
Write-Host "[OK] Pacote para cliente: $zip" -ForegroundColor Green
