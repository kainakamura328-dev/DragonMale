# Changelog

## CPU Whisper backend migration
- Replaced the previous local STT runtime/model initialization with whisper.cpp CLI and multilingual large-v3-turbo Q5_0 model.
- Added first-run PC-side download of the official whisper.cpp Windows x64 runtime and model; CI remains limited to compiling the app.
- Kept microphone and PC loopback recognition as independent worker instances.
- Added 16 kHz conversion, rolling overlapping audio windows, and silence-based utterance finalization.
- Retained semantic chunking and Cloudflare Free translation flow; no TTS or paid fallback added.
- Important: current CLI-window approach reloads the model per window and is not yet a low-latency persistent streaming backend. Windows build and hardware tests are still required.
