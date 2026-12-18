# Sherpa-ONNX model files

Place one compatible streaming transducer model in each language folder, for example:

- `ko/encoder.onnx`
- `ko/decoder.onnx`
- `ko/joiner.onnx`
- `ko/tokens.txt`
- `en/encoder.onnx`
- `en/decoder.onnx`
- `en/joiner.onnx`
- `en/tokens.txt`

Use model packages explicitly marked for Sherpa-ONNX online/streaming transducer recognition. Arbitrary offline Whisper ONNX files are not compatible with this adapter. Model weights are not included in this source package.
