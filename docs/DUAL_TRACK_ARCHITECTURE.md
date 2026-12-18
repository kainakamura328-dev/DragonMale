# DragonMale Translate v0.10.0 — Dual-Track target architecture

## Track A: live path
1. Capture mic and Windows loopback independently.
2. Feed each source into its own Sherpa-ONNX online stream at the configured source language.
3. Update a provisional caption from partial results (target UI refresh cadence: 100 ms; this is not a recognition-latency guarantee).
4. A semantic boundary evaluator decides when a stable phrase is ready. Do not send every 100 ms snapshot to translation.
5. Send each phrase once to a verified free translation backend.
6. In a later release, pass translated text to local CosyVoice 2 and schedule audio playback in source order.

## Track B: correction path
1. On VAD endpoint, close the utterance buffer and assign a monotonically increasing utterance ID.
2. Submit the full utterance audio to Cloudflare Whisper Large-v3 Turbo.
3. Replace provisional caption text with the confirmed transcript.
4. Compare confirmed text with already translated phrase spans; translate only uncovered text.
5. Never replay a phrase already spoken. Reject stale results from older utterance IDs.

## Resource and privacy constraints
- Separate mic and loopback buffers, recognizer streams, language settings, and sequence counters.
- Bound all queues. Drop stale provisional work rather than allowing minutes of backlog.
- Cloudflare receives audio; the configured text translation provider receives recognized text.
- No automatic paid fallback, no automatic subscription, and no card-required service may be silently enabled.
- Store speaker reference audio only with explicit consent and provide user-controlled deletion.

## Important timing note
The 0.1-second cadence is a UI/audio-feed target, not a promise that words are recognized within 100 ms. Cloudflare Whisper is the final batch correction path, not a streaming token endpoint. A 0.3-second silence endpoint is configurable and must be tested to avoid cutting natural pauses.


## v0.10.0 implementation wiring

- Two independent Sherpa-ONNX online recognizers are now instantiated when recording starts: one for the configured microphone language and one for the configured PC-loopback language.
- Model layout expected beside the executable: `models/sherpa-onnx/ko/`, `models/sherpa-onnx/en/` (and corresponding language folders), each containing a compatible transducer `encoder.onnx`, `decoder.onnx`, `joiner.onnx`, and `tokens.txt`.
- Microphone audio is converted to mono float and resampled to 16 kHz before Sherpa ingestion; WASAPI loopback is already converted to mono 16 kHz. Partial hypotheses update the source transcript immediately.
- Existing Cloudflare Whisper Large-v3-Turbo remains the end-of-segment refinement track. Existing MyMemory translation runs on recognized Cloudflare segments and displays translated text. It is not a Cerebras integration and is not guaranteed to be token-streaming.
- Sherpa native support is conditional at build time. Build with `SHERPA_ONNX_ROOT` pointing to a compatible Windows SDK/runtime. Without the SDK or model files, the application falls back to the existing Cloudflare batch STT + MyMemory translation path.
- This source package does not bundle Sherpa model weights or native DLLs. They must be obtained separately under their respective licenses.
