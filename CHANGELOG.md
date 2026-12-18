# Changelog

## v0.12.3
- Enforced a hard stage gate: no SDK or model download before the initial C++ build succeeds.
- SDK download now retries, times out, validates the archive and extracted header/import library, and recovers from interrupted partial downloads.
- Model download remains after the final Sherpa-linked EXE has been verified.
- Retained the QJsonArray `at(0)` correction in the translation error parser.

# Changelog

## v0.12.0
- Changed active pipeline to local Sherpa-ONNX STT -> semantic chunk gate -> Cloudflare Workers AI M2M100 text translation.
- Removed Cloudflare Whisper and MyMemory from the active real-time path.
- Separate microphone/PC track captions and translation queues.
- Refuses to silently fall back to cloud audio recognition when local models are unavailable.
- TTS and offline translation remain out of scope.

## v0.12.1
- Reordered Windows CPU build: compile application code first, then fetch Sherpa-ONNX SDK, relink the final executable, and download language models only after the final build.
