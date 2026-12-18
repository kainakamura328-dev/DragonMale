# v0.11.0 implementation status

## Included in this source package
- Preserves independent microphone capture and Windows WASAPI system-loopback capture.
- Creates separate Sherpa-ONNX online recognizers for microphone and PC audio when the SDK and matching language models are installed.
- Feeds microphone mono audio (resampled to 16 kHz) and PC loopback mono 16 kHz audio to their respective local streams.
- Shows changing partial hypotheses in the source-text area. These are provisional captions, not guaranteed word-by-word streaming.
- Preserves Cloudflare Workers AI Whisper Large-v3-Turbo as the existing cloud segment/final recognition path.
- Preserves MyMemory as the currently wired text-translation path.
- Adds selectable local Sherpa execution provider at build time: CPU or CUDA. The CUDA build retries CPU initialization if CUDA recognizer creation fails.
- No paid-provider fallback, automatic subscription, or automatic billing path is added.

## CPU Edition
- Configure with `-DDMT_STT_PROVIDER=CPU`.
- Requires a CPU-enabled Sherpa-ONNX Windows x64 SDK/runtime and compatible streaming model files to activate local STT.
- Runs local recognition on CPU; does not require NVIDIA hardware.

## NVIDIA Edition
- Configure with `-DDMT_STT_PROVIDER=CUDA`.
- Requires an NVIDIA GPU, CUDA-enabled Sherpa-ONNX Windows x64 SDK/runtime, and matching CUDA/cuDNN runtime DLLs.
- Requests Sherpa provider `cuda`; if CUDA recognizer initialization fails, retries with `cpu`.
- The NVIDIA RTX 5050 8GB is the target hardware profile, but actual speed and memory headroom must be measured on the user's PC.

## Required model layout
Each configured language needs a compatible online transducer model directory beside the executable:

```text
models/sherpa-onnx/ko/encoder.onnx
models/sherpa-onnx/ko/decoder.onnx
models/sherpa-onnx/ko/joiner.onnx
models/sherpa-onnx/ko/tokens.txt
models/sherpa-onnx/en/encoder.onnx
models/sherpa-onnx/en/decoder.onnx
models/sherpa-onnx/en/joiner.onnx
models/sherpa-onnx/en/tokens.txt
```

The SDK and model weights are not bundled in these source archives. Model compatibility and language coverage must be verified for each selected language.

## Limitations and verification
- The Sherpa partial-caption path is local; it does not yet feed partial semantic units into the translation service. Current text translation still starts from the existing Cloudflare recognized segments and MyMemory path.
- Cloudflare Whisper Large-v3-Turbo is a batch endpoint, not token-level WebSocket streaming.
- The Sherpa decode calls currently occur from the capture callbacks; moving inference to dedicated worker threads is a required stability/performance improvement before calling this production-ready.
- Two independent recognizers load two model instances. NVIDIA VRAM use depends on the selected models and must be measured.
- No Windows Qt/MSVC build or actual CUDA runtime test has been performed in this environment. No EXE is included.
