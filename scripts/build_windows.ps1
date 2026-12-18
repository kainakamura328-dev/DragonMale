param(
    [ValidateSet('CPU', 'CUDA')]
    [string]$SttProvider = 'CPU',
    [string]$SherpaOnnxRoot = $env:SHERPA_ONNX_ROOT
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root ("build-windows-$SttProvider")
$distDir = Join-Path $root ("dist-$SttProvider")
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw 'CMake가 없습니다. Visual Studio 2022 C++ 데스크톱 개발 워크로드와 CMake를 설치하세요.' }

$qtCandidates = @()
if ($env:Qt6_DIR) { $qtCandidates += $env:Qt6_DIR }
if ($env:CMAKE_PREFIX_PATH) { $qtCandidates += $env:CMAKE_PREFIX_PATH }
$qtCandidates += @('C:\Qt\6.8.3\msvc2022_64','C:\Qt\6.8.2\msvc2022_64','C:\Qt\6.7.3\msvc2022_64','C:\Qt\6.6.3\msvc2022_64')
$qtPath = $null
foreach ($candidate in $qtCandidates) { if ($candidate -and (Test-Path (Join-Path $candidate 'lib\cmake\Qt6\Qt6Config.cmake'))) { $qtPath = $candidate; break } }
if (!$qtPath) { throw 'Qt 6 MSVC 2022 64-bit를 찾지 못했습니다.' }

# STAGE 1: strictly compile the application sources without downloading any Sherpa SDK or models.
Write-Host ''
Write-Host '========== 1/5: 기본 C++ 빌드 (다운로드 없음) ==========' -ForegroundColor Cyan
$baseArgs = @('-S',$root,'-B',$buildDir,'-G','Visual Studio 17 2022','-A','x64',"-DCMAKE_PREFIX_PATH=$qtPath", "-DDMT_STT_PROVIDER=$SttProvider", '-DSHERPA_ONNX_ROOT=')
& cmake @baseArgs
if ($LASTEXITCODE -ne 0) { throw '1차 CMake 구성 실패. 다운로드는 실행하지 않았습니다.' }
& cmake --build $buildDir --config Release --parallel 2
if ($LASTEXITCODE -ne 0) { throw '1차 C++ 컴파일 실패. SDK/모델 다운로드는 실행하지 않았습니다.' }
Write-Host '1차 C++ 빌드 성공. 이제부터 SDK 준비를 진행합니다.' -ForegroundColor Green

# STAGE 2: SDK download only after stage 1 succeeds.
if ($SttProvider -eq 'CPU' -and !$SherpaOnnxRoot) {
  Write-Host '========== 2/5: Sherpa-ONNX CPU SDK 다운로드 ==========' -ForegroundColor Cyan
  & (Join-Path $PSScriptRoot 'prepare_sherpa_cpu.ps1')
  if ($LASTEXITCODE -ne 0) { throw 'Sherpa SDK 준비 실패. 음성 모델 다운로드는 실행하지 않았습니다.' }
  $SherpaOnnxRoot = Join-Path $root 'external\sherpa-onnx-sdk'
}
if ($SttProvider -eq 'CUDA' -and !$SherpaOnnxRoot) { throw 'CUDA용 Sherpa SDK 경로를 -SherpaOnnxRoot로 지정하세요.' }
if (!$SherpaOnnxRoot -or !(Test-Path (Join-Path $SherpaOnnxRoot 'include\sherpa-onnx\c-api\c-api.h'))) { throw "Sherpa-ONNX C API header를 찾지 못했습니다: $SherpaOnnxRoot" }

# STAGE 3: reconfigure and link the actual local-STT runtime.
Write-Host '========== 3/5: Sherpa 연결 최종 EXE 빌드 ==========' -ForegroundColor Cyan
$finalArgs = @('-S',$root,'-B',$buildDir,'-G','Visual Studio 17 2022','-A','x64',"-DCMAKE_PREFIX_PATH=$qtPath", "-DDMT_STT_PROVIDER=$SttProvider", "-DSHERPA_ONNX_ROOT=$SherpaOnnxRoot")
& cmake @finalArgs
if ($LASTEXITCODE -ne 0) { throw 'Sherpa 연결 CMake 구성 실패. 모델 다운로드는 실행하지 않았습니다.' }
& cmake --build $buildDir --config Release --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'Sherpa 연결 최종 빌드 실패. 모델 다운로드는 실행하지 않았습니다.' }
$exe = Join-Path $buildDir 'Release\DragonMale_Translate.exe'
if (!(Test-Path $exe)) { throw "EXE 생성 확인 실패: $exe" }

# STAGE 4: model downloads only after final EXE exists.
Write-Host '========== 4/5: 최종 EXE 생성 확인 후 한국어/영어 모델 다운로드 ==========' -ForegroundColor Cyan
& (Join-Path $PSScriptRoot 'download_models.ps1') -Languages @('ko','en')
if ($LASTEXITCODE -ne 0) { throw '모델 다운로드 실패. EXE는 생성되어 있습니다.' }

# STAGE 5: deployment packaging.
Write-Host '========== 5/5: 배포 폴더 구성 ==========' -ForegroundColor Cyan
if (Test-Path $distDir) { Remove-Item $distDir -Recurse -Force }
New-Item -ItemType Directory -Path $distDir | Out-Null
Copy-Item $exe $distDir
$externalDlls = Join-Path $root 'external'
if (Test-Path $externalDlls) { Get-ChildItem $externalDlls -Filter '*.dll' -File -Recurse | ForEach-Object { Copy-Item $_.FullName $distDir -Force } }
foreach ($dllFolder in @((Join-Path $SherpaOnnxRoot 'bin'),(Join-Path $SherpaOnnxRoot 'lib'))) { if (Test-Path $dllFolder) { Get-ChildItem $dllFolder -Filter '*.dll' -File | ForEach-Object { Copy-Item $_.FullName $distDir -Force } } }
$modelsDir = Join-Path $root 'models'
if (Test-Path $modelsDir) { Copy-Item $modelsDir $distDir -Recurse -Force }
$deployTool = Join-Path $qtPath 'bin\windeployqt.exe'
if (!(Test-Path $deployTool)) { throw "windeployqt를 찾지 못했습니다: $deployTool" }
& $deployTool --release --no-translations (Join-Path $distDir 'DragonMale_Translate.exe')
if ($LASTEXITCODE -ne 0) { throw 'Qt 런타임 배포 실패.' }
$multimediaPlugins = Join-Path $qtPath 'plugins\multimedia'
if (!(Test-Path $multimediaPlugins)) { throw "Qt Multimedia 플러그인 없음: $multimediaPlugins" }
New-Item -ItemType Directory -Force (Join-Path $distDir 'plugins') | Out-Null
Copy-Item $multimediaPlugins (Join-Path $distDir 'plugins') -Recurse -Force
if (!(Test-Path (Join-Path $distDir 'plugins\multimedia'))) { throw 'Qt Multimedia 플러그인 배포 확인 실패.' }
Write-Host "빌드 및 모델 설치 완료: $(Join-Path $distDir 'DragonMale_Translate.exe')" -ForegroundColor Green
