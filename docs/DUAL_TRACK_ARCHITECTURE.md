# DragonMale Translate v0.11.0 — dual-track architecture

## Audio tracks
1. Capture microphone and Windows system loopback independently.
2. Feed each source into its own Sherpa-ONNX online stream with the configured language model.
3. Display provisional partial captions as recognition updates.
4. On VAD/segment boundaries, retain the existing Cloudflare Whisper batch recognition and MyMemory translation path.

## Compute profiles
- CPU Edition: `DMT_STT_PROVIDER=CPU`, Sherpa provider `cpu`.
- NVIDIA Edition: `DMT_STT_PROVIDER=CUDA`, Sherpa provider `cuda`, CPU retry if CUDA recognizer initialization fails.
- The CUDA edition must link against a Sherpa-ONNX SDK built with GPU support and load compatible CUDA/cuDNN runtime libraries.

## Important limitations
- Current local partial hypotheses are displayed but are not yet translated immediately as semantic units.
- Cloudflare Whisper is batch inference, not a token-level streaming endpoint.
- TTS is not implemented.
- Sherpa inference currently runs from audio callbacks; moving it to dedicated worker threads is needed to prevent capture/UI contention.
- Two recognizers load separate model instances. GPU memory and throughput need measurement with the selected language models.
- No paid fallback or automatic billing is allowed.
