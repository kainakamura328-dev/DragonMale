$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'build-windows'
$distDir = Join-Path $root 'dist'

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw 'CMake가 없습니다. Visual Studio 2022의 C++ 데스크톱 개발 워크로드와 CMake를 설치하세요.'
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

cmake -S $root -B $buildDir -G 'Visual Studio 17 2022' -A x64 -DCMAKE_PREFIX_PATH="$qtPath"
cmake --build $buildDir --config Release

$exe = Join-Path $buildDir 'Release\DragonMale_Translate.exe'
if (-not (Test-Path $exe)) { throw "실행 파일 생성에 실패했습니다: $exe" }

if (Test-Path $distDir) { Remove-Item $distDir -Recurse -Force }
New-Item -ItemType Directory -Path $distDir | Out-Null
Copy-Item $exe $distDir
New-Item -ItemType Directory -Force (Join-Path $distDir 'scripts') | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'download_stt_model.ps1') (Join-Path $distDir 'scripts')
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
Write-Host '빌드 완료:' -ForegroundColor Green
Write-Host (Join-Path $distDir 'DragonMale_Translate.exe')
Write-Host '처음 실행 시 프로그램의 모델 다운로드 버튼을 눌러 Whisper base 모델(약 150MB)을 내려받으세요.'
Write-Host 'dist 폴더 전체를 함께 보관/전달하세요. 실행 파일만 따로 옮기면 Qt DLL이 없어 실행되지 않을 수 있습니다.'
