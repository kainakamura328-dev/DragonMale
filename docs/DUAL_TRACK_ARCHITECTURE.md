# Dual-track audio architecture

Track A (microphone) and Track B (Windows WASAPI loopback) feed separate Whisper CPU adapter instances. Each instance accumulates mono audio, resamples to 16 kHz, and submits overlapping six-second WAV windows every three seconds to whisper.cpp. Provisional text updates the corresponding live caption. Silence finalizes the utterance. `SemanticChunker` commits only meaningful clauses, which are sent as text to Cloudflare Workers AI M2M100. The two directions remain independent.

This implementation is windowed CLI inference, not true incremental token streaming. Since the CLI reloads the model for each window, latency may be high; benchmark both tracks before relying on it for live conversation.
