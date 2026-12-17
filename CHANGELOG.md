# Changelog

## 0.5.1
- Fixed the sample-dialog callback compile error by calling the existing `MainWindow::appendHistoryEntry` member instead of referencing a local lambda from a nested callback.
- Renamed the microphone read buffer from `data` to `audioChunk` to avoid hiding `QWidget::data` under MSVC warnings.
- Updated the CMake project version to 0.5.1.


## 0.3.0
- Added actual microphone device discovery and selection with Qt Multimedia.
- Added user-controlled microphone start/stop, capture duration, received-byte counter and RMS input meter.
- Audio is measured locally only; no recording-to-file or network transmission.
- Added Qt Multimedia runtime plugin packaging to Windows build scripts.
- Updated implementation status and microphone test instructions.

## 0.4.0
- 왼쪽 사이드바 5개 메뉴를 실제 페이지 전환과 연결
- 음성 및 화자 페이지에 기존 마이크 기능과 음성 출력 설정 배치
- 대화 기록 페이지 및 로컬 저장/삭제 구현
- 연결 관리 페이지에서 STT/번역/TTS/Telegram 상태를 투명하게 표시
- 환경 설정 페이지에 번역 방향 및 개인정보 안내 추가

## 0.5.0
- Integrated whisper.cpp v1.7.6 as a local CPU speech-to-text engine.
- Added microphone PCM buffering in memory and mono/resampling preprocessing.
- Added multilingual transcription with auto language detection and explicit language selection.
- Added model path selection and one-click PowerShell download of the multilingual base model.
- Added asynchronous transcription so the UI remains responsive, with a four-thread CPU cap.
- Displayed recognized text in the source pane and persisted transcripts to local conversation history.
- Kept target-language translation explicitly marked as not connected; no fake translated output.
