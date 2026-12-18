param([switch]$Force)
$ErrorActionPreference='Stop'
$root=Join-Path $env:LOCALAPPDATA 'DragonMaleTranslate'
$runtime=Join-Path $root 'runtime\sherpa'
$models=Join-Path $root 'models\sherpa-onnx'
$work=Join-Path $root 'download-cache'
New-Item -ItemType Directory -Force $work | Out-Null
function Download($url,$out,$label) {
  if ((Test-Path $out) -and (Get-Item $out).Length -gt 1MB -and !$Force) { Write-Host "$label already downloaded"; return }
  if (Test-Path $out) { Remove-Item $out -Force }
  Write-Host "Downloading on this PC: $label"
  $curl=(Get-Command curl.exe -ErrorAction Stop).Source
  & $curl --fail --location --show-error --progress-bar --connect-timeout 30 --max-time 900 --retry 2 --output $out $url
  if ($LASTEXITCODE -ne 0 -or !(Test-Path $out) -or (Get-Item $out).Length -lt 1MB) { throw "Download failed: $label" }
}
function ExtractTar($archive,$dest) {
  if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
  New-Item -ItemType Directory -Force $dest | Out-Null
  & tar.exe -xjf $archive -C $dest
  if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $archive" }
}
$sdkArchive=Join-Path $work 'sherpa-onnx-v2.0.4-win-x64-shared-MT-Release-no-tts.tar.bz2'
if (!(Test-Path (Join-Path $runtime 'bin\sherpa-onnx-c-api.dll')) -or $Force) {
  Download 'https://github.com/k2-fsa/sherpa-onnx/releases/download/v2.0.4/sherpa-onnx-v2.0.4-win-x64-shared-MT-Release-no-tts.tar.bz2' $sdkArchive 'Sherpa-ONNX CPU runtime'
  $tmp=Join-Path $work 'sdk-extract'; ExtractTar $sdkArchive $tmp
  New-Item -ItemType Directory -Force $runtime | Out-Null
  Get-ChildItem $tmp -Filter '*.dll' -Recurse -File | Copy-Item -Destination $runtime -Force
  $dll=Get-ChildItem $runtime -Filter '*sherpa*.dll' -File | Select-Object -First 1
  if (!$dll) { throw 'Sherpa DLL missing after extraction.' }
  Get-ChildItem $tmp -Directory | ForEach-Object { Get-ChildItem $_.FullName -Directory -ErrorAction SilentlyContinue | Where-Object Name -eq 'bin' | ForEach-Object { Get-ChildItem $_.FullName -Filter '*.dll' -File | Copy-Item -Destination $runtime -Force } }
}
$catalog=@{
 ko=@{name='sherpa-onnx-streaming-zipformer-korean-2024-06-16';url='https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-streaming-zipformer-korean-2024-06-16.tar.bz2'}
 en=@{name='sherpa-onnx-streaming-zipformer-en-2023-06-26';url='https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-streaming-zipformer-en-2023-06-26.tar.bz2'}
}
foreach($lang in @('ko','en')) {
 $dest=Join-Path $models $lang
 if ((Test-Path (Join-Path $dest 'tokens.txt')) -and (Get-ChildItem $dest -Filter 'encoder*.onnx' -ErrorAction SilentlyContinue) -and !$Force) { Write-Host "$lang model already installed"; continue }
 $a=Join-Path $work ($catalog[$lang].name+'.tar.bz2')
 Download $catalog[$lang].url $a "$lang speech model"
 $tmp=Join-Path $work ($catalog[$lang].name+'-extract'); ExtractTar $a $tmp
 $model=Get-ChildItem $tmp -Directory | Select-Object -First 1
 if (!$model) { throw "Model archive invalid: $lang" }
 New-Item -ItemType Directory -Force $dest | Out-Null
 Get-ChildItem $model.FullName -File | Where-Object { $_.Name -match '^(encoder|decoder|joiner).*\.onnx$|^tokens\.txt$' } | Copy-Item -Destination $dest -Force
 if (!(Test-Path (Join-Path $dest 'tokens.txt')) -or !(Get-ChildItem $dest -Filter 'encoder*.onnx')) { throw "Model validation failed: $lang" }
}
Write-Host 'DragonMale Translate local AI assets installed successfully.'
