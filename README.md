# DragonMale Translate v0.12.3 — Semantic Live Translation

## Current scope
- Local Sherpa-ONNX real-time speech recognition for microphone and PC system audio, independently.
- Live provisional captions.
- Meaning/stability-aware chunking: only sufficiently complete clauses/utterances are sent for translation.
- Online AI translation through Cloudflare Workers AI `@cf/meta/m2m100-1.2b`.
- Separate CPU and NVIDIA CUDA editions.
- TTS and fully offline translation are intentionally excluded from this phase.

## Required setup
- Qt 6.8+ with MSVC 2022 x64 and CMake.
- Sherpa-ONNX C API Windows x64 SDK/runtime matching the selected provider.
- One compatible online transducer model directory per selected language under `models/sherpa-onnx/<language>` with encoder, decoder, joiner and `tokens.txt`.
- Cloudflare Account ID and API Token with Workers AI permission for text translation only. The audio itself is not sent to Cloudflare.

## Build order (CPU)
Run `powershell -ExecutionPolicy Bypass -File scripts/build_windows.ps1 -SttProvider CPU`. The script first configures and compiles the Qt/C++ application with Sherpa disabled. If this first build fails, it stops immediately and downloads neither the Sherpa SDK nor speech models. Only after that succeeds does it download/verify the CPU SDK, perform the final Sherpa-linked EXE build, and then download the Korean/English models.

## Manual Build
CPU: `cmake -S . -B build-cpu -DDMT_STT_PROVIDER=CPU -DSHERPA_ONNX_ROOT=<sdk>`
NVIDIA: `cmake -S . -B build-cuda -DDMT_STT_PROVIDER=CUDA -DSHERPA_ONNX_ROOT=<cuda-sdk>`

See `docs/SEMANTIC_TRANSLATION.md` and `docs/IMPLEMENTATION_STATUS.md` for behavior and limitations.

## Download Korean and English streaming models
Run `powershell -ExecutionPolicy Bypass -File scripts/download_models.ps1 -Languages ko,en`. This downloads official model archives and extracts the model files. Model downloads require an internet connection and are stored locally for later offline STT.

See `docs/NVIDIA_BUILD.md` for CUDA SDK requirements. The CPU runtime preparation helper is `scripts/prepare_sherpa_cpu.ps1`.
