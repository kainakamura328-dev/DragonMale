# Architecture — 0.8.0

## Independent audio input paths
- Microphone input: Qt Multimedia `QAudioSource` → mono PCM buffer → four-second chunks → local Whisper.cpp.
- PC playback input: Windows WASAPI shared-mode loopback → mono 16 kHz float buffer → four-second chunks → local Whisper.cpp.
- Capture continues while a chunk is being recognized and translated.
- Recognized chunk text is sent to MyMemory free translation and appended to the source/translation panes.
- One cached Whisper context is reused to avoid loading the model for every chunk. Inference is serialized in a worker thread to keep memory and CPU use bounded.
- Microphone translation direction: selected input language → selected output language. PC playback direction: selected output language → selected input language.

## Streaming boundary and latency limits
This version uses fixed, non-overlapping four-second windows. It starts STT/translation before the user stops recording, but it does not yet use VAD or semantic boundary detection. A window may split a phrase; incomplete context can reduce translation quality. Each chunk's translation starts after that chunk's STT completes. Audio capture continues in parallel, and subsequent chunks are processed in order. If local inference or the free translation service is slower than incoming speech, a backlog can form.

## System mix limitations
WASAPI loopback captures the default Windows render endpoint mix. It does not identify individual processes or speakers. Apps routed to a different output endpoint may not be included. Protected/DRM audio and exclusive-mode paths may not be capturable. Microphone echo can duplicate PC playback if speakers are used; headphones are recommended.

## Privacy and cost
Audio is processed locally by Whisper. Only recognized text is sent to the free MyMemory translation endpoint. No paid fallback or automatic billing is implemented. Users should notify and obtain consent from other participants before capturing conversations.

## Not yet implemented
- VAD/semantic segmentation and context-aware correction of partial translations.
- Token-level simultaneous STT and translation for the same audio window.
- Per-application audio capture and process-level source separation.
- Speaker diarization, TTS, voice adaptation, synchronized translated playback.
- Verified free local MT fallback and Telegram integration.
