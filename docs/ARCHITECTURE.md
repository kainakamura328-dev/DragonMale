# Architecture — 0.9.2

## Capture
- Microphone: Qt Multimedia QAudioSource → mono float buffer.
- System playback: Windows WASAPI loopback → mono 16 kHz float buffer.
- Two capture streams are independent and continue while cloud work runs.

## VAD segment pipeline
- Every 500 ms, the scheduler inspects buffered samples.
- It waits for at least 1.0 s, then looks for a 220 ms low-RMS silence boundary.
- A segment is capped at 3.0 s; after capture stops, a remaining tail of at least 0.55 s can be flushed.
- Each segment is resampled to mono 16 kHz PCM16 WAV and base64-encoded into a JSON request.

## Cloud STT
- Endpoint: Cloudflare Workers AI REST API.
- Model: `@cf/openai/whisper-large-v3-turbo`.
- The official model catalog marks this model as Batch, not real-time streaming.
- The application therefore approximates live transcription by uploading short VAD segments. It does not receive interim token updates while a segment is still being spoken.

## Translation
- After each STT segment returns, its recognized text is sent to MyMemory.
- Microphone: selected input language → selected output language.
- PC playback: selected output language → selected input language.
- The scheduler dispatches microphone and PC segments to separate asynchronous workers; audio capture remains concurrent.

## Cost and privacy
- Cloudflare Free currently includes 10,000 Neurons/day. Whisper Large-v3 Turbo is listed at 46.63 Neurons/audio minute.
- Exceeding Free quota must result in a failed request; the app has no paid provider fallback.
- The app cannot enforce the Cloudflare account's billing-plan/payment-method state.
- Audio segments go to Cloudflare; recognized text goes to MyMemory.
- API tokens are protected with Windows DPAPI before QSettings persistence.

## Out of scope
- TTS / speech playback
- True interim WebSocket STT
- Full semantic streaming with context-aware transcript revisions
- Speaker diarization and per-app system audio capture
