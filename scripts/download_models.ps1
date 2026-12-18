param(
  [ValidateSet('ko','en')][string[]]$Languages = @('ko','en'),
  [string]$ModelRoot = (Join-Path (Split-Path -Parent $PSScriptRoot) 'models\sherpa-onnx')
)
$ErrorActionPreference = 'Stop'
$catalog = @{
  ko = @{ Name='sherpa-onnx-streaming-zipformer-korean-2024-06-16'; Url='https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-streaming-zipformer-korean-2024-06-16.tar.bz2' }
  en = @{ Name='sherpa-onnx-streaming-zipformer-en-2023-06-26'; Url='https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-streaming-zipformer-en-2023-06-26.tar.bz2' }
}
New-Item -ItemType Directory -Force $ModelRoot | Out-Null
foreach ($lang in $Languages) {
  $item = $catalog[$lang]
  if (!$item) { throw "지원 모델 카탈로그가 없습니다: $lang" }
  $dest = Join-Path $ModelRoot $lang
  if ((Get-ChildItem $dest -Filter 'tokens.txt' -ErrorAction SilentlyContinue) -and
      (Get-ChildItem $dest -Filter 'encoder*.onnx' -ErrorAction SilentlyContinue)) {
    Write-Host "$lang 모델이 이미 있습니다. 건너뜁니다."; continue
  }
  New-Item -ItemType Directory -Force $dest | Out-Null
  $archive = Join-Path $env:TEMP ($item.Name + '.tar.bz2')
  Write-Host "$lang 음성인식 모델 다운로드 중..."
  Invoke-WebRequest -Uri $item.Url -OutFile $archive
  $temp = Join-Path $env:TEMP ($item.Name + '-extract')
  if (Test-Path $temp) { Remove-Item $temp -Recurse -Force }
  New-Item -ItemType Directory -Force $temp | Out-Null
  tar -xjf $archive -C $temp
  $modelDir = Get-ChildItem $temp -Directory | Select-Object -First 1
  if (!$modelDir) { throw "모델 압축을 해제하지 못했습니다: $lang" }
  Get-ChildItem $modelDir.FullName -File | Where-Object { $_.Name -match '^(encoder|decoder|joiner).*\.onnx$|^tokens\.txt$' } | Copy-Item -Destination $dest -Force
  if (!(Test-Path (Join-Path $dest 'tokens.txt')) -or !(Get-ChildItem $dest -Filter 'encoder*.onnx')) { throw "모델 파일 검증 실패: $lang" }
  Remove-Item $archive -Force
  Remove-Item $temp -Recurse -Force
  Write-Host "$lang 모델 설치 완료: $dest" -ForegroundColor Green
}
