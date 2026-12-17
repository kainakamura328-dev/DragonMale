# Third-party notices

## whisper.cpp

This project links the `whisper.cpp` C/C++ inference library (version tag v1.7.6) from ggml-org.
Repository: https://github.com/ggml-org/whisper.cpp
License: MIT. The upstream license text is distributed with the fetched dependency source during CMake configuration/build.

The multilingual Whisper model is downloaded separately by the user from the Hugging Face `ggerganov/whisper.cpp` model repository. Model weights are not embedded in this source ZIP or the Windows build artifact.
