# DragonMale Translate CPU v0.13.0

GitHub Actions builds and packages only the Qt/C++ application. It does **not** download Sherpa-ONNX or speech models. When the user starts recording on their own Windows PC for the first time, the EXE invokes `setup/install_runtime_on_pc.ps1` to download the CPU runtime and Korean/English models into `%LOCALAPPDATA%\DragonMaleTranslate`.

The Sherpa C API is loaded dynamically at runtime; no Sherpa SDK import library is required by the CI build.

## Build

Use the GitHub Actions workflow `Windows CPU Edition build`. The artifact contains `DragonMale_Translate.exe` and `setup/install_runtime_on_pc.ps1`. Keep the `setup` folder beside the EXE.

## First run

Select Start/Record in the app. If local AI assets are missing, the app downloads them on this PC and reports progress. Downloads are reused on later launches. The app requires an internet connection for first-run setup and Cloudflare Free credentials for online translation.

No paid provider fallback or automatic billing is configured.
