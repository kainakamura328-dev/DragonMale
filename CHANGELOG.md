# Changelog

## v0.11.0 — CPU / NVIDIA editions
- Added separate CPU and CUDA build profiles for Sherpa-ONNX local streaming STT.
- NVIDIA build requests CUDA and retries CPU if CUDA recognizer initialization fails.
- Build script accepts `-SttProvider CPU|CUDA` and `-SherpaOnnxRoot`.
- Added runtime status text showing the provider selected for microphone and PC streams.
- Corrected implementation documentation to distinguish partial local captions from cloud segment translation.

## 0.10.0 — Dual-track foundation
- Preserved Cloudflare Whisper Large-v3 Turbo as the full-utterance correction path.
- Added an optional native Sherpa-ONNX streaming C-API adapter and CMake SDK integration switch.
- Added the target dual-track architecture and explicit implementation/verification boundaries.
- Corrected the UI privacy notice: the currently wired STT path sends audio to Cloudflare.
- No Cerebras, Groq, or CosyVoice 2 integration is claimed in this release; no paid fallback is introduced.

## 0.9.1 — Explicit bidirectional languages and noise reduction
- Separate explicit selectors for the user's microphone language and the conversation partner's PC-audio language.
- Microphone audio is transcribed in the user's selected language and translated into the partner's language.
- PC loopback audio is transcribed in the partner's selected language and translated into the user's language.
- Added gentle high-pass filtering and soft noise gating before STT; relaxed VAD silence threshold to reduce clipping.
- TTS remains disabled; no paid API fallback is added.

## 0.9.1 — Online STT and utterance translation
- Added Cloudflare Workers AI Whisper Large-v3 Turbo REST transcription for short VAD segments.
- Added VAD-oriented segment extraction and immediate per-segment MyMemory text translation.
- Added separate Cloudflare account/token fields; Windows DPAPI protects the API token at rest.
- Documented that Whisper Large-v3 Turbo is a batch model; this is chunked near-real-time, not interim WebSocket streaming.
- Windows build and physical-device tests remain pending.

## v0.10.0 dual-track wiring update
- Wired separate Sherpa-ONNX streaming recognizers to microphone and PC loopback capture.
- Added 16 kHz resampling for microphone capture and immediate partial-caption display.
- Kept Cloudflare Whisper final segment recognition and existing MyMemory translation as the online refinement/translation path.
- Sherpa support requires a separately installed Windows SDK/runtime and language-specific model weights; neither is bundled.
