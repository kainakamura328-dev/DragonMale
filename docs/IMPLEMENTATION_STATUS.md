# v0.12.0 implementation status — semantic live translation

## Implemented in source
- Microphone and Windows WASAPI system audio are independently captured.
- Both tracks are fed to separate local Sherpa-ONNX online recognizers; no audio is uploaded for recognition.
- Sherpa partial hypotheses are shown as provisional live captions.
- A semantic chunk gate accumulates the changing hypothesis and commits only at punctuation/clause boundaries, a stable grammatically plausible pause, or the recognizer endpoint. It avoids translating every partial update.
- Committed chunks are queued and translated asynchronously using Cloudflare Workers AI `@cf/meta/m2m100-1.2b`.
- Each track has its own source/target language direction and translation label.
- Duplicate partial hypotheses are not independently translated; the chunker tracks already committed text.
- Cloudflare Whisper audio transcription and MyMemory are no longer in the active live path.
- No TTS is included. No audio is sent to Cloudflare for STT.
- HTTP 429 and service errors stop that translation request; there is no paid-provider fallback.

## Important limitations / verification
- The semantic gate is a local linguistic/stability heuristic, not a separate LLM semantic-classification request. It uses punctuation, stable pauses and incomplete-ending guards to avoid fragment spam. It requires real conversation testing and tuning.
- Cloudflare M2M100 is a neural translation model. Cloudflare currently lists a unit price; free allowance and billing settings depend on the user's account. The application does not switch providers or intentionally upgrade a plan. Keep billing disabled/payment method absent if maintaining a strict zero-cost policy.
- The C++ Sherpa recognizer still needs a compatible Windows x64 SDK/runtime and matching streaming model files. `scripts/build_windows.ps1` runs `scripts/download_models.ps1` to download the documented Korean and English streaming models automatically; the downloader can also be run separately. The app refuses to fall back to cloud audio transcription if local models are missing. The CPU SDK has a preparation helper; CUDA requires a CUDA-enabled Sherpa build and compatible CUDA/cuDNN runtime.
- The current capture callback still invokes Sherpa decode synchronously; moving decode to dedicated worker threads remains a required optimization before production use.
- No Windows Qt/MSVC build, model runtime test, or real-time latency benchmark has been performed in this environment. No EXE is included.

- The included model downloader covers the documented Korean and English streaming transducer models only; other language choices require a matching model.
