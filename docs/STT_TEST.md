# Speech recognition test checklist

1. On a Windows x64 PC, launch the app and allow the first-run Whisper runtime/model download (about 547 MiB for the model).
2. Confirm `%LOCALAPPDATA%\DragonMaleTranslate\runtime\whisper\whisper-cli.exe` exists.
3. Confirm `%LOCALAPPDATA%\DragonMaleTranslate\models\whisper\ggml-large-v3-turbo-q5_0.bin` is 574,041,195 bytes and passes the installer SHA256 check.
4. Test Korean microphone speech alone and compare the recognized transcript with the spoken sentence.
5. Test English PC playback alone.
6. Enable both tracks and measure recognition delay, CPU usage, and dropped/duplicated text.
7. Stop, clear the screen, and restart repeatedly; verify no old captions or translation results return.

Record actual word error rate and latency. Do not assume accuracy or real-time performance from the model name alone.
