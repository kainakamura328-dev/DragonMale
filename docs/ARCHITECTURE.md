# Architecture v0.12.0

- Microphone capture: Qt Multimedia, mono float PCM.
- PC system capture: Windows WASAPI loopback, independent mono 16 kHz stream.
- Local speech recognition: separate Sherpa-ONNX online transducer recognizer per source.
- Semantic chunking: stable partial text, punctuation/clause boundaries, and Sherpa endpoint flush.
- Online translation: Cloudflare Workers AI `@cf/meta/m2m100-1.2b` receives only committed text chunks.
- No audio upload for STT, no TTS, no fully offline translation in this phase.
- No paid-provider fallback. Cloudflare account-level billing remains the account owner's responsibility; keep a no-payment/no-billing configuration for a strict zero-cost setup.
