$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$modelDir = Join-Path $root 'models'
$modelPath = Join-Path $modelDir 'ggml-base.bin'
$modelUrl = 'https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin'

New-Item -ItemType Directory -Force -Path $modelDir | Out-Null
if ((Test-Path $modelPath) -and ((Get-Item $modelPath).Length -gt 100MB)) {
    Write-Host "Whisper base model already exists: $modelPath"
    exit 0
}

if (Test-Path $modelPath) { Remove-Item $modelPath -Force }
Write-Host 'Downloading the multilingual Whisper base model (about 150 MB)...'
Invoke-WebRequest -Uri $modelUrl -OutFile $modelPath
if (!(Test-Path $modelPath) -or ((Get-Item $modelPath).Length -lt 100MB)) {
    Remove-Item $modelPath -Force -ErrorAction SilentlyContinue
    throw 'Model download is incomplete. Check your internet connection and retry.'
}
Write-Host "Model installed: $modelPath"
