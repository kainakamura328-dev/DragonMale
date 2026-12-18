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
    throw 'CMake가 없습니다. Visual Studio 2022의 C++ 데스크톱 개발 워크로드와 CMake를 설치하세요.'
}

# Prepare language models automatically. The application stores them locally.
& (Join-Path $PSScriptRoot 'download_models.ps1') -Languages @('ko','en')
if ($SttProvider -eq 'CPU' -and !$SherpaOnnxRoot) {
    & (Join-Path $PSScriptRoot 'prepare_sherpa_cpu.ps1')
    $SherpaOnnxRoot = Join-Path $root 'external\sherpa-onnx-sdk'
}
if ($SttProvider -eq 'CUDA' -and !$SherpaOnnxRoot) {
    throw 'NVIDIA Edition에는 CUDA 12.x와 cuDNN으로 빌드한 Sherpa-ONNX SDK 경로가 필요합니다. docs\NVIDIA_BUILD.md를 확인하고 -SherpaOnnxRoot로 지정하세요.'
}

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
        $qtPath = $candidate
        break
    }
}
if (-not $qtPath) {
    throw 'Qt 6 MSVC 2022 64-bit를 찾지 못했습니다. Qt 온라인 설치 프로그램에서 Qt 6의 MSVC 2022 64-bit 구성요소를 설치하고 다시 실행하세요.'
}

$cmakeArgs = @('-S', $root, '-B', $buildDir, '-G', 'Visual Studio 17 2022', '-A', 'x64', "-DCMAKE_PREFIX_PATH=$qtPath", "-DDMT_STT_PROVIDER=$SttProvider")
if ($SherpaOnnxRoot) {
    if (-not (Test-Path (Join-Path $SherpaOnnxRoot 'include\sherpa-onnx\c-api\c-api.h'))) {
        throw "Sherpa-ONNX C API header를 찾지 못했습니다: $SherpaOnnxRoot"
    }
    $cmakeArgs += "-DSHERPA_ONNX_ROOT=$SherpaOnnxRoot"
} else {
    throw 'Sherpa-ONNX SDK가 필요합니다. 로컬 음성인식 없이 빌드하지 않습니다.'
}
& cmake @cmakeArgs
cmake --build $buildDir --config Release

$exe = Join-Path $buildDir 'Release\DragonMale_Translate.exe'
if (-not (Test-Path $exe)) { throw "실행 파일 생성에 실패했습니다: $exe" }

if (Test-Path $distDir) { Remove-Item $distDir -Recurse -Force }
New-Item -ItemType Directory -Path $distDir | Out-Null
Copy-Item $exe $distDir
if ($SherpaOnnxRoot) {
    $externalDlls = Join-Path $root 'external'
    if (Test-Path $externalDlls) { Get-ChildItem $externalDlls -Filter '*.dll' -File | ForEach-Object { Copy-Item $_.FullName $distDir -Force } }
    foreach ($dllFolder in @((Join-Path $SherpaOnnxRoot 'bin'), (Join-Path $SherpaOnnxRoot 'lib'))) {
        if (Test-Path $dllFolder) {
            Get-ChildItem $dllFolder -Filter '*.dll' -File | ForEach-Object {
                Copy-Item $_.FullName $distDir -Force
            }
        }
    }
}
if ($SttProvider -eq 'CUDA' -and $env:CUDA_PATH) {
    $cudaBin = Join-Path $env:CUDA_PATH 'bin'
    if (Test-Path $cudaBin) {
        $cudaPatterns = @('cudart64_*.dll', 'cublas64_*.dll', 'cublasLt64_*.dll', 'cudnn*.dll')
        foreach ($pattern in $cudaPatterns) {
            Get-ChildItem $cudaBin -Filter $pattern -File -ErrorAction SilentlyContinue | ForEach-Object {
                Copy-Item $_.FullName $distDir -Force
            }
        }
    }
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
Write-Host "빌드 완료 ($SttProvider):" -ForegroundColor Green
Write-Host (Join-Path $distDir 'DragonMale_Translate.exe')
if ($SttProvider -eq 'CUDA') {
    Write-Host 'NVIDIA Edition: CUDA-enabled Sherpa-ONNX SDK와 호환 CUDA/cuDNN 런타임이 필요합니다.'
    Write-Host 'CUDA 초기화 실패 시 Sherpa recognizer는 CPU로 재시도합니다.'
} else {
    Write-Host 'CPU Edition: Sherpa-ONNX CPU SDK를 사용합니다.'
}
Write-Host '첫 실행 시 음성 및 화자 화면에서 Cloudflare Account ID와 API Token을 입력하세요.'
Write-Host 'dist 폴더 전체를 함께 보관/전달하세요. 실행 파일만 따로 옮기면 Qt DLL이 없어 실행되지 않을 수 있습니다.'
