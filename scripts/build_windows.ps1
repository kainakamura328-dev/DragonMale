param(
    [ValidateSet('CPU', 'CUDA')]
    [string]$SttProvider = 'CPU',
    [string]$SherpaOnnxRoot = $env:SHERPA_ONNX_ROOT
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root ("build-windows-$SttProvider")
$distDir = Join-Path $root ("dist-$SttProvider")

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw 'CMake가 없습니다. Visual Studio 2022 C++ 데스크톱 개발 워크로드와 CMake를 설치하세요.'
}

# 1) Qt를 확인하고, Sherpa SDK/음성 모델 다운로드 전에 앱 코드를 먼저 컴파일합니다.
$qtCandidates = @()
if ($env:Qt6_DIR) { $qtCandidates += $env:Qt6_DIR }
if ($env:CMAKE_PREFIX_PATH) { $qtCandidates += $env:CMAKE_PREFIX_PATH }
$qtCandidates += @(
    'C:\Qt\6.8.3\msvc2022_64',
    'C:\Qt\6.8.2\msvc2022_64',
    'C:\Qt\6.7.3\msvc2022_64',
    'C:\Qt\6.6.3\msvc2022_64'
)
$qtPath = $null
foreach ($candidate in $qtCandidates) {
    if ($candidate -and (Test-Path (Join-Path $candidate 'lib\cmake\Qt6\Qt6Config.cmake'))) {
        $qtPath = $candidate; break
    }
}
if (-not $qtPath) {
    throw 'Qt 6 MSVC 2022 64-bit를 찾지 못했습니다. Qt 6 MSVC 2022 64-bit 구성요소를 설치하세요.'
}

Write-Host ''
Write-Host '[1/5] 기본 C++ 코드 컴파일 (SDK/모델 다운로드 전)' -ForegroundColor Cyan
$cmakeArgs = @('-S', $root, '-B', $buildDir, '-G', 'Visual Studio 17 2022', '-A', 'x64', "-DCMAKE_PREFIX_PATH=$qtPath", "-DDMT_STT_PROVIDER=$SttProvider")
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw '기본 CMake 구성에 실패했습니다.' }
cmake --build $buildDir --config Release --parallel 2
if ($LASTEXITCODE -ne 0) { throw '기본 C++ 컴파일에 실패했습니다.' }

# 2) 앱 코드 컴파일이 성공한 뒤에만 Sherpa SDK를 준비합니다.
if ($SttProvider -eq 'CPU' -and !$SherpaOnnxRoot) {
    Write-Host '[2/5] Sherpa-ONNX CPU SDK 다운로드 및 설치' -ForegroundColor Cyan
    & (Join-Path $PSScriptRoot 'prepare_sherpa_cpu.ps1')
    $SherpaOnnxRoot = Join-Path $root 'external\sherpa-onnx-sdk'
}
if ($SttProvider -eq 'CUDA' -and !$SherpaOnnxRoot) {
    throw 'NVIDIA Edition에는 CUDA 지원 Sherpa-ONNX SDK가 필요합니다. -SherpaOnnxRoot로 지정하세요.'
}
if (-not $SherpaOnnxRoot -or -not (Test-Path (Join-Path $SherpaOnnxRoot 'include\sherpa-onnx\c-api\c-api.h'))) {
    throw "Sherpa-ONNX C API header를 찾지 못했습니다: $SherpaOnnxRoot"
}

# 3) Sherpa SDK를 연결해 최종 실행 파일을 다시 구성/링크합니다.
Write-Host '[3/5] Sherpa-ONNX 연결 및 최종 Release 빌드' -ForegroundColor Cyan
$finalArgs = @('-S', $root, '-B', $buildDir, '-G', 'Visual Studio 17 2022', '-A', 'x64', "-DCMAKE_PREFIX_PATH=$qtPath", "-DDMT_STT_PROVIDER=$SttProvider", "-DSHERPA_ONNX_ROOT=$SherpaOnnxRoot")
& cmake @finalArgs
if ($LASTEXITCODE -ne 0) { throw 'Sherpa 연결 CMake 구성에 실패했습니다.' }
cmake --build $buildDir --config Release --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'Sherpa 연결 최종 빌드에 실패했습니다.' }
$exe = Join-Path $buildDir 'Release\DragonMale_Translate.exe'
if (-not (Test-Path $exe)) { throw "실행 파일 생성에 실패했습니다: $exe" }

# 4) 최종 실행 파일 생성 후에 한국어/영어 모델을 다운로드합니다.
Write-Host '[4/5] 한국어 및 영어 스트리밍 모델 다운로드' -ForegroundColor Cyan
& (Join-Path $PSScriptRoot 'download_models.ps1') -Languages @('ko','en')

# 5) 배포 폴더 구성
Write-Host '[5/5] 배포 파일 구성' -ForegroundColor Cyan
if (Test-Path $distDir) { Remove-Item $distDir -Recurse -Force }
New-Item -ItemType Directory -Path $distDir | Out-Null
Copy-Item $exe $distDir
$externalDlls = Join-Path $root 'external'
if (Test-Path $externalDlls) { Get-ChildItem $externalDlls -Filter '*.dll' -File -Recurse | ForEach-Object { Copy-Item $_.FullName $distDir -Force } }
foreach ($dllFolder in @((Join-Path $SherpaOnnxRoot 'bin'), (Join-Path $SherpaOnnxRoot 'lib'))) {
    if (Test-Path $dllFolder) { Get-ChildItem $dllFolder -Filter '*.dll' -File | ForEach-Object { Copy-Item $_.FullName $distDir -Force } }
}
$modelsDir = Join-Path $root 'models'
if (Test-Path $modelsDir) { Copy-Item $modelsDir $distDir -Recurse -Force }
$deployTool = Join-Path $qtPath 'bin\windeployqt.exe'
if (-not (Test-Path $deployTool)) { throw "windeployqt를 찾지 못했습니다: $deployTool" }
& $deployTool --release --no-translations (Join-Path $distDir 'DragonMale_Translate.exe')
if ($LASTEXITCODE -ne 0) { throw 'Qt 런타임 배포에 실패했습니다.' }
$multimediaPlugins = Join-Path $qtPath 'plugins\multimedia'
if (-not (Test-Path $multimediaPlugins)) { throw "Qt Multimedia 플러그인을 찾지 못했습니다: $multimediaPlugins" }
New-Item -ItemType Directory -Force (Join-Path $distDir 'plugins') | Out-Null
Copy-Item $multimediaPlugins (Join-Path $distDir 'plugins') -Recurse -Force
if (-not (Test-Path (Join-Path $distDir 'plugins\multimedia'))) { throw 'Qt Multimedia 플러그인 배포를 확인하지 못했습니다.' }

Write-Host ''
Write-Host "빌드 및 모델 설치 완료 ($SttProvider):" -ForegroundColor Green
Write-Host (Join-Path $distDir 'DragonMale_Translate.exe')
Write-Host 'dist 폴더 전체를 함께 보관/전달하세요.'
