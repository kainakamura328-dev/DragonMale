param([switch]$Force)
$ErrorActionPreference = 'Stop'
$root = Join-Path $env:LOCALAPPDATA 'DragonMaleTranslate'
$runtime = Join-Path $root 'runtime\whisper'
$modelDir = Join-Path $root 'models\whisper'
$work = Join-Path $root 'download-cache'
New-Item -ItemType Directory -Force $runtime,$modelDir,$work | Out-Null
function Download([string]$url,[string]$out,[string]$label,[long]$minBytes=1000000) {
  if ((Test-Path $out) -and (Get-Item $out).Length -ge $minBytes -and !$Force) { Write-Host "$label already downloaded"; return }
  if (Test-Path $out) { Remove-Item $out -Force }
  Write-Host "Downloading on this PC: $label"
  $curl = (Get-Command curl.exe -ErrorAction Stop).Source
  & $curl --fail --location --show-error --progress-bar --connect-timeout 30 --max-time 1800 --retry 3 --output $out $url
  if ($LASTEXITCODE -ne 0 -or !(Test-Path $out) -or (Get-Item $out).Length -lt $minBytes) { throw "Download failed: $label" }
}
$zip = Join-Path $work 'whisper-bin-x64.zip'
$cli = Join-Path $runtime 'whisper-cli.exe'
if (!(Test-Path $cli) -or $Force) {
  Download 'https://github.com/ggml-org/whisper.cpp/releases/download/b5907/whisper-bin-x64.zip' $zip 'Whisper CPU runtime'
  $extract = Join-Path $work 'whisper-runtime-extract'
  if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
  Expand-Archive -LiteralPath $zip -DestinationPath $extract -Force
  $exe = Get-ChildItem $extract -Filter 'whisper-cli.exe' -Recurse -File | Select-Object -First 1
  if (!$exe) { $exe = Get-ChildItem $extract -Filter 'whisper.exe' -Recurse -File | Select-Object -First 1 }
  if (!$exe) { throw 'whisper-cli.exe was not found in the official release archive.' }
  Copy-Item $exe.FullName $runtime -Force
  Get-ChildItem $exe.DirectoryName -Filter '*.dll' -File | Copy-Item -Destination $runtime -Force
  if (!(Test-Path $cli)) {
    $legacy = Join-Path $runtime 'whisper.exe'
    if (!(Test-Path $legacy)) { throw 'Whisper executable install validation failed.' }
  }
}
$model = Join-Path $modelDir 'ggml-large-v3-turbo-q5_0.bin'
if ((Test-Path $model) -and (Get-Item $model).Length -ne 574041195) { Remove-Item $model -Force }
if (!(Test-Path $model) -or $Force) {
  Download 'https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin' $model 'Whisper large-v3-turbo Q5_0 multilingual model' 500000000
}
$expected = 574041195
$actual = (Get-Item $model).Length
if ($actual -ne $expected) { throw "Model size validation failed. Expected $expected bytes, got $actual bytes. Delete $model and retry." }
$hash = (Get-FileHash -LiteralPath $model -Algorithm SHA256).Hash.ToLowerInvariant()
if ($hash -ne '394221709cd5ad1f40c46e6031ca61bce88931e6e088c188294c6d5a55ffa7e2') { throw 'Model SHA256 validation failed. Delete the damaged model and retry.' }
foreach ($lang in @('ko','en','ja','zh','de','fr','es','nl')) {
  $dir = Join-Path $modelDir $lang
  New-Item -ItemType Directory -Force $dir | Out-Null
  Set-Content -LiteralPath (Join-Path $dir 'language.txt') -Value $lang -Encoding ascii
}
Write-Host 'Whisper CPU runtime and multilingual model installed and validated.'
Write-Host "Runtime: $runtime"
Write-Host "Model: $model"
