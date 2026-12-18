# Implementation status

- Independent microphone and Windows loopback capture retained.
- Previous local STT adapter replaced with whisper.cpp CLI adapter.
- Model: multilingual `large-v3-turbo` Q5_0, downloaded on the end-user PC (not in CI).
- Separate per-track language selection retained.
- Rolling overlapping audio windows and silence-based endpoint finalization implemented.
- Semantic chunking and Cloudflare Free text translation retained.
- No audio upload for STT, no TTS, no paid fallback, no automatic billing.

## Not yet verified

- Windows MSVC/Qt build has not been run in this environment.
- No real microphone/loopback accuracy or latency test has been completed.
- The CLI currently reloads the 547 MiB model on every window. This may cause substantial latency, especially with both tracks active. A persistent `whisper-server` integration is the next required performance improvement.
