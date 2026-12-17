# Architecture — 0.3.0

- `ui/`: Qt dashboard, user-triggered microphone capture controls and meter
- `audio/`: audio engine contracts and subsequent streaming pipeline implementation
- `ai/`: provider-neutral STT/translation/TTS contracts
- `adapters/`: app-specific integrations (Telegram TDLib planned)
- `core/`: settings and application orchestration

## Current microphone path

Windows audio input device → Qt Multimedia `QAudioSource` → transient PCM buffers → local RMS input meter → buffer discarded.

No audio is written to disk or sent to a service in this milestone. STT, translation, TTS, speaker diarization and network orchestration are not connected yet.

## Planned next path

Microphone capture → VAD/stream chunker → STT provider → context-aware translation → TTS provider → synchronized output. Each provider will be replaceable, and external transmission will require explicit user control.
