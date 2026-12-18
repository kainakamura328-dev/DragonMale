# Semantic-chunk live translation

1. Microphone and PC loopback are independent audio tracks.
2. Each track feeds a separate Sherpa-ONNX online recognizer locally.
3. Partial recognition is displayed immediately but is not sent to translation on every update.
4. `SemanticChunker` commits a chunk at punctuation, after a stable pause when the ending appears complete, or at Sherpa endpoint.
5. The committed text is sent once to Cloudflare Workers AI M2M100 with the corresponding source/target language pair.
6. Translation responses are appended under the matching track. Failed requests are reported; there is no automatic paid fallback.

The stability gate is intentionally conservative. Punctuation and endpoint flushes are reliable boundaries; pause-based mid-utterance commits are heuristic and must be tuned with actual speech samples. The translator receives only committed semantic chunks, never every partial hypothesis.
