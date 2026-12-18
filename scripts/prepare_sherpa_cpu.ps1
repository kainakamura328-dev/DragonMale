$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$downloadRoot = Join-Path $root 'external\sherpa-onnx-download'
$sdkRoot = Join-Path $root 'external\sherpa-onnx-sdk'
$archive = Join-Path $env:TEMP 'sherpa-onnx-v2.0.4-win-x64-shared-MT-Release-no-tts.tar.bz2'
$url = 'https://github.com/k2-fsa/sherpa-onnx/releases/download/v2.0.4/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release-no-tts.tar.bz2'
if (!(Test-Path $downloadRoot)) {
  New-Item -ItemType Directory -Force $downloadRoot | Out-Null
  Write-Host 'Sherpa-ONNX CPU Windows x64 SDK 다운로드 중...'
  Invoke-WebRequest -Uri $url -OutFile $archive
  tar -xjf $archive -C $downloadRoot
  Remove-Item $archive -Force
}
$header = Get-ChildItem $downloadRoot -Filter 'c-api.h' -Recurse | Where-Object { $_.FullName -match 'sherpa-onnx\\c-api\\c-api.h$' } | Select-Object -First 1
$lib = Get-ChildItem $downloadRoot -Filter '*.lib' -Recurse | Select-Object -First 1
if (!$header -or !$lib) { throw 'Sherpa-ONNX C API header/import library를 찾지 못했습니다.' }
$includeRoot = Split-Path (Split-Path (Split-Path $header.FullName -Parent) -Parent) -Parent
$sourceSdkRoot = Split-Path $includeRoot -Parent
if (Test-Path $sdkRoot) { Remove-Item $sdkRoot -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $sdkRoot 'include') | Out-Null
New-Item -ItemType Directory -Force (Join-Path $sdkRoot 'lib') | Out-Null
Copy-Item (Join-Path $includeRoot '*') (Join-Path $sdkRoot 'include') -Recurse -Force
Get-ChildItem $downloadRoot -Filter '*.lib' -Recurse | Copy-Item -Destination (Join-Path $sdkRoot 'lib') -Force
Get-ChildItem $downloadRoot -Filter '*.dll' -Recurse | ForEach-Object { Copy-Item $_.FullName (Join-Path $root 'external') -Force }
if (!(Test-Path (Join-Path $sdkRoot 'include\sherpa-onnx\c-api\c-api.h')) -or !(Get-ChildItem (Join-Path $sdkRoot 'lib') -Filter '*.lib')) {
  throw 'Sherpa-ONNX SDK 정리/검증에 실패했습니다.'
}
Write-Host "SHERPA_ONNX_ROOT=$sdkRoot" -ForegroundColor Green
