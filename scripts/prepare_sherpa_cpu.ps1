$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$externalRoot = Join-Path $root 'external'
$downloadRoot = Join-Path $externalRoot 'sherpa-onnx-download'
$sdkRoot = Join-Path $externalRoot 'sherpa-onnx-sdk'
$archive = Join-Path $env:TEMP 'sherpa-onnx-v2.0.4-win-x64-shared-MT-Release-no-tts.tar.bz2'
$url = 'https://github.com/k2-fsa/sherpa-onnx/releases/download/v2.0.4/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release-no-tts.tar.bz2'

function Test-Sdk([string]$path) {
  return (Test-Path (Join-Path $path 'include\sherpa-onnx\c-api\c-api.h')) -and
    (@(Get-ChildItem (Join-Path $path 'lib') -Filter '*.lib' -File -ErrorAction SilentlyContinue).Count -gt 0)
}
if (Test-Sdk $sdkRoot) {
  Write-Host "Sherpa-ONNX SDK already verified. Reusing: $sdkRoot" -ForegroundColor Green
  return
}

# Remove incomplete remnants so a previous interrupted download cannot be mistaken for success.
if (Test-Path $downloadRoot) { Remove-Item $downloadRoot -Recurse -Force }
if (Test-Path $sdkRoot) { Remove-Item $sdkRoot -Recurse -Force }
if (Test-Path $archive) { Remove-Item $archive -Force }
New-Item -ItemType Directory -Force $downloadRoot | Out-Null
Write-Host 'Sherpa-ONNX CPU SDK download starts now (the first C++ build has already succeeded).' -ForegroundColor Cyan
$downloaded = $false
for ($attempt = 1; $attempt -le 3; $attempt++) {
  try {
    Write-Host "SDK download attempt $attempt/3 ..."
    $ProgressPreference = 'SilentlyContinue'
    Invoke-WebRequest -Uri $url -OutFile $archive -TimeoutSec 600
    if (!(Test-Path $archive) -or (Get-Item $archive).Length -lt 1MB) { throw 'Downloaded archive is missing or unexpectedly small.' }
    $downloaded = $true
    break
  } catch {
    Write-Warning "Download attempt failed: $($_.Exception.Message)"
    if (Test-Path $archive) { Remove-Item $archive -Force }
    if ($attempt -lt 3) { Start-Sleep -Seconds (5 * $attempt) }
  }
}
if (!$downloaded) { throw 'Sherpa-ONNX SDK download failed after 3 attempts. No model download was started.' }

try {
  tar -xjf $archive -C $downloadRoot
  if ($LASTEXITCODE -ne 0) { throw 'tar extraction failed.' }
  $header = Get-ChildItem $downloadRoot -Filter 'c-api.h' -Recurse -File | Where-Object { $_.FullName -match 'sherpa-onnx\\c-api\\c-api.h$' } | Select-Object -First 1
  $libs = @(Get-ChildItem $downloadRoot -Filter '*.lib' -Recurse -File)
  if (!$header -or $libs.Count -eq 0) { throw 'Sherpa-ONNX header/import library not found in archive.' }
  $includeRoot = Split-Path (Split-Path (Split-Path $header.FullName -Parent) -Parent) -Parent
  New-Item -ItemType Directory -Force (Join-Path $sdkRoot 'include') | Out-Null
  New-Item -ItemType Directory -Force (Join-Path $sdkRoot 'lib') | Out-Null
  Copy-Item (Join-Path $includeRoot '*') (Join-Path $sdkRoot 'include') -Recurse -Force
  $libs | Copy-Item -Destination (Join-Path $sdkRoot 'lib') -Force
  Get-ChildItem $downloadRoot -Filter '*.dll' -Recurse -File | ForEach-Object { Copy-Item $_.FullName $externalRoot -Force }
  if (!(Test-Sdk $sdkRoot)) { throw 'Extracted SDK validation failed.' }
  Write-Host "Sherpa-ONNX SDK installed and verified: $sdkRoot" -ForegroundColor Green
} catch {
  if (Test-Path $sdkRoot) { Remove-Item $sdkRoot -Recurse -Force }
  throw
} finally {
  if (Test-Path $archive) { Remove-Item $archive -Force }
}
