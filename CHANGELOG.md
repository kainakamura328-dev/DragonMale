# Changelog

## 0.9.2
- Lower-latency voice segmentation: short phrases can close after 0.55 seconds with a 180 ms silence boundary; 3 seconds remains a hard maximum.
- Add pre-STT speech-activity validation to avoid sending silence/very-low-level noise to Cloudflare.
- Empty/no-speech recognition results are not appended to either transcript or translation pane.
- Keep microphone and PC loopback processing concurrent within each submitted batch; no TTS added.

## 0.9.1 — Explicit bidirectional languages and noise reduction
- Separate explicit selectors for the user's microphone language and the conversation partner's PC-audio language.
- Microphone audio is transcribed in the user's selected language and translated into the partner's language.
- PC loopback audio is transcribed in the partner's selected language and translated into the user's language.
- Removed automatic language detection from the selector to prevent empty/wrong source-target mappings; old saved "자동 감지" settings migrate to Korean/English defaults.
- Added gentle high-pass filtering and soft noise gating before STT; relaxed VAD silence threshold to reduce clipping.
- TTS remains disabled; no paid API fallback is added.


## 0.9.1 — Online STT and utterance translation
- Removed local Whisper.cpp and model download dependency.
- Added Cloudflare Workers AI Whisper Large-v3 Turbo REST transcription for short VAD segments.
- Added VAD-oriented segment extraction and immediate per-segment MyMemory text translation.
- Added separate Cloudflare account/token fields; Windows DPAPI protects the API token at rest.
- Disabled TTS controls and excluded speech generation from this release.
- Kept simultaneous microphone and Windows system-loopback audio capture.
- Documented that Whisper Large-v3 Turbo is a batch model; this is chunked near-real-time, not interim WebSocket streaming.
- Windows build and physical-device tests remain pending.

## 0.8.0
- Added simultaneous microphone and Windows system playback capture.
- Added four-second local Whisper transcription and MyMemory translation.
