# DragonMale Translate CPU Edition v0.14.0

Windows x64 desktop application for independent microphone and PC-system-audio capture, local speech recognition, and semantic-chunk online translation. Text-to-speech is not included in this stage.

## Local speech recognition

The CPU edition uses **whisper.cpp** with the multilingual `large-v3-turbo` Q5_0 model. GitHub Actions builds only the Qt/C++ application; it does not download the runtime or the approximately 547 MiB model. On the first recording attempt, the app runs `setup/install_runtime_on_pc.ps1` on the user's PC and installs the runtime/model under `%LOCALAPPDATA%\DragonMaleTranslate`. The model is multilingual; the selected input/output language is passed separately for each audio track.

Audio from the microphone and Windows loopback is processed independently. The current adapter uses overlapping six-second WAV windows with a three-second hop and silence-based utterance finalization. This is **windowed batch inference**, not token-level streaming; CPU speed and latency must be measured on the target PC. The large model may lag on some CPUs, especially when both audio tracks are active.

## Build

Use the GitHub Actions workflow `Windows CPU Edition build`. The artifact contains `DragonMale_Translate.exe` and `setup/install_runtime_on_pc.ps1`. Keep the `setup` folder beside the EXE.

## First run

Start recording. If the local Whisper runtime/model is missing, the app downloads them on this PC. An internet connection is required for first-run setup and Cloudflare Free credentials are required for online translation. The original audio is not uploaded by the STT adapter. No paid provider fallback or automatic billing is configured.

## Important limitations

- This source change has not yet been validated by a Windows MSVC/Qt build or a real microphone accuracy/latency test.
- Whisper CLI is started for each recognition window, which reloads the model and can cause significant latency. A persistent `whisper-server` backend is the next optimization before calling this truly real-time.
- The large-v3-turbo Q5_0 model improves recognition capability over the previous small streaming model, but cannot guarantee a specific accuracy percentage.
