# v0.10.0 Dual-Track implementation status

## Included in this source package
- Preserved the v0.9.1 microphone and WASAPI loopback capture paths.
- Preserved Cloudflare Workers AI `@cf/openai/whisper-large-v3-turbo` as the utterance-level correction/confirmation STT path.
- Preserved MyMemory translation as the currently wired text-translation path.
- Added a native Sherpa-ONNX online-streaming C-API adapter (`src/adapters/sherpa/`). It accepts incremental mono float PCM, emits changed partial text, and emits endpoint results.
- Added optional CMake integration. Set `SHERPA_ONNX_ROOT` to a compatible SDK distribution to compile the native adapter.
- Updated the privacy notice so it no longer incorrectly claims the current app uses local Whisper.
- No paid-provider fallback or automatic paid upgrade was added.

## Not yet connected / not included
- The new Sherpa adapter is not yet wired into the live microphone and PC-loopback capture callbacks or transcript UI. It is an integration module, not an active runtime path in this build.
- A Korean and an English streaming model package is not bundled. The adapter expects a compatible transducer model directory containing `encoder.onnx`, `decoder.onnx`, `joiner.onnx`, and `tokens.txt`. The correct model package must be selected and tested for each language.
- Cerebras is not connected. API availability, account-specific free tier, rate limits, and no-card/no-billing eligibility must be verified before implementation.
- CosyVoice 2 is not connected. A local inference runtime, compatible model weights, voice consent workflow, and CPU performance test are still required.
- Groq is not connected and is not an automatic fallback.
- The current Cloudflare + MyMemory pipeline remains the only fully wired speech-to-text/text-translation route in this source tree.

## Important existing limitation
The current v0.9.1-derived scheduler has one in-flight cloud transcription worker. It can defer processing while a request is running; therefore it is not yet the final bounded, independent dual-track scheduler. Do not describe the current app as delivering first translated audio while the speaker is still talking.

## Build and verification
- Windows Qt/MSVC build has not been run in this environment.
- Sherpa-ONNX adapter compilation has not been verified against a pinned SDK binary.
- No EXE is included in this source archive.
- No latency, transcription accuracy, translation quality, or CPU/RAM benchmark is claimed.

## Next implementation gates
1. Pin a Sherpa-ONNX release and verified Korean/English streaming model packages.
2. Wire separate Sherpa streams to mic and PC audio, with independent model/language selection and partial-caption UI.
3. Implement bounded parallel Cloudflare finalization workers with sequence IDs, overlap deduplication, and stale-result rejection.
4. Replace MyMemory with a verified no-card/no-auto-billing translation option only if its terms and limits meet the zero-cost rule.
5. Integrate and benchmark CosyVoice 2 locally before enabling speech playback.
