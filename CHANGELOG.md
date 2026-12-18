# Changelog

## 0.8.0
- Added automatic chunked live transcription while microphone and PC loopback capture continue.
- Translate each recognized chunk before the recording session ends; source and translation panes update incrementally.
- Keep a single Whisper CPU model context loaded between chunks to reduce reload overhead.
- Flush the final audio tail after capture stops.
- This is fixed-window streaming (4-second chunks), not yet VAD/semantic-boundary streaming; chunk boundaries can split phrases and translation may need context.


## 0.7.0
- Added simultaneous microphone and Windows system-output capture.
- Added WASAPI loopback capture on a dedicated worker thread.
- Added independent Whisper recognition and opposite-direction translation for microphone and PC playback streams.
- Added source labels to transcript and translation output.
- Documented system-mix capture limitations and consent/privacy considerations.

## 0.6.1
- Moved recording and translation actions to the dashboard.
- Added local Whisper.cpp speech recognition and MyMemory text translation.
