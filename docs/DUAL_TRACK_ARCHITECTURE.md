# Dual-track architecture

Track A (microphone) and Track B (Windows WASAPI loopback) each feed their own local Sherpa-ONNX streaming recognizer. Partial hypotheses update their own live caption. `SemanticChunker` commits a clause only when punctuation is present, a sufficiently long stable pause ends on a plausible clause boundary, or Sherpa reports an endpoint. Only committed text is sent to Cloudflare Workers AI M2M100. Each track translates from its configured language to the opposite configured language.

The microphone and PC audio never share a recognizer state or translation direction.
