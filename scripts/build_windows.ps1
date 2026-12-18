param([ValidateSet('CPU')][string]$SttProvider = 'CPU')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'build-windows-CPU'
$distDir = Join-Path $root 'dist-CPU'
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw 'CMake가 없습니다. Visual Studio 2022 C++ 데스크톱 개발 워크로드와 CMake를 설치하세요.' }
$qtCandidates = @()
if ($env:Qt6_DIR) { $qtCandidates += $env:Qt6_DIR }
if ($env:CMAKE_PREFIX_PATH) { $qtCandidates += $env:CMAKE_PREFIX_PATH }
$qtCandidates += @('C:\Qt\6.8.3\msvc2022_64','C:\Qt\6.8.2\msvc2022_64','C:\Qt\6.7.3\msvc2022_64')
$qtPath = $null
foreach ($candidate in $qtCandidates) { if ($candidate -and (Test-Path (Join-Path $candidate 'lib\cmake\Qt6\Qt6Config.cmake'))) { $qtPath = $candidate; break } }
if (!$qtPath) { throw 'Qt 6 MSVC 2022 64-bit를 찾지 못했습니다.' }
Write-Host 'Building DragonMale Translate EXE only. No Sherpa SDK or model downloads will run on this build PC.' -ForegroundColor Cyan
& cmake -S $root -B $buildDir -G 'Visual Studio 17 2022' -A x64 "-DCMAKE_PREFIX_PATH=$qtPath" "-DDMT_STT_PROVIDER=$SttProvider"
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }
& cmake --build $buildDir --config Release --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'C++ build failed.' }
$exe = Join-Path $buildDir 'Release\DragonMale_Translate.exe'
if (!(Test-Path $exe)) { throw "EXE not found: $exe" }
if (Test-Path $distDir) { Remove-Item $distDir -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $distDir 'setup') | Out-Null
Copy-Item $exe $distDir
Copy-Item (Join-Path $PSScriptRoot 'install_runtime_on_pc.ps1') (Join-Path $distDir 'setup')
& (Join-Path $qtPath 'bin\windeployqt.exe') --release --no-translations (Join-Path $distDir 'DragonMale_Translate.exe')
if ($LASTEXITCODE -ne 0) { throw 'windeployqt failed.' }
Write-Host "EXE package ready: $distDir\DragonMale_Translate.exe" -ForegroundColor Green
Write-Host 'Sherpa runtime and speech models will be downloaded later by the EXE on the end-user PC.' -ForegroundColor Green
