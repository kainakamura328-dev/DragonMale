# Semantic translation

1. Microphone and PC loopback audio are captured independently.
2. Each track feeds its own local whisper.cpp CPU recognizer.
3. The recognizer produces rolling-window text; the UI shows it as provisional text.
4. `SemanticChunker` commits a clause at punctuation, after a stable pause when the ending appears complete, or at the recognizer's silence endpoint.
5. Only committed text is sent to Cloudflare Workers AI M2M100. No audio is uploaded for recognition.
