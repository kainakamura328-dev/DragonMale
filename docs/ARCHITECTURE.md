# Architecture

- Audio capture: microphone and Windows WASAPI loopback are independent tracks.
- Local speech recognition: each track uses whisper.cpp CPU with multilingual large-v3-turbo Q5_0.
- Recognition adapter: six-second overlapping WAV windows, three-second hop, per-track language selection, and silence-based finalization.
- Semantic chunking: only completed clauses are sent to Cloudflare Workers AI M2M100.
- No original audio is sent to the translation service; only recognized text is sent.
- Text-to-speech is not part of this stage.

The current CLI adapter reloads the model for each window and is a functional integration draft, not yet a production low-latency streaming engine. A persistent whisper-server backend and real Windows latency/accuracy tests remain necessary.
