# DragonMale Translate CPU Edition — v0.11.0


Windows 11 x64 / C++20 / Qt 6.4+ 실시간 양방향 문자 통역 소스입니다. 음성생성(TTS)은 아직 포함하지 않습니다.

## CPU 전용 빌드 방식

### CPU Edition (기본값)
```powershell
.\scripts\build_windows.ps1 -SttProvider CPU -SherpaOnnxRoot "C:\SDK\sherpa-onnx-cpu"
```
CPU 전용 Sherpa-ONNX SDK를 사용합니다. NVIDIA GPU가 없어도 실행할 수 있습니다.

`SHERPA_ONNX_ROOT`를 지정하지 않으면 앱은 빌드될 수 있지만 로컬 Sherpa 음성인식은 포함되지 않습니다. 이 경우 기존 Cloudflare STT + MyMemory 번역 경로만 사용할 수 있습니다.

## 오디오/AI 처리 구조
- 마이크와 PC 시스템 오디오를 별도 스트림으로 수집합니다.
- Sherpa-ONNX 로컬 스트리밍 STT가 두 스트림의 임시 자막을 생성합니다.
- Cloudflare Workers AI Whisper Large-v3-Turbo는 기존 구간 인식/보정 경로로 유지됩니다.
- MyMemory는 현재 연결된 텍스트 번역 경로입니다.
- Sherpa 임시 자막을 의미 단위로 즉시 번역하는 semantic streaming은 아직 구현되지 않았습니다.
- CosyVoice 2 등 음성 생성(TTS)은 아직 구현되지 않았습니다.

## 로컬 모델 배치
실행 파일 옆에 언어별 모델을 배치합니다. 모델 디렉터리에는 호환되는 `encoder.onnx`, `decoder.onnx`, `joiner.onnx`, `tokens.txt`가 필요합니다.

```text
models/sherpa-onnx/ko/
models/sherpa-onnx/en/
```

언어별 모델의 실제 지원 여부와 정확도는 모델별로 확인해야 합니다. SDK, DLL, 모델 가중치는 소스 ZIP에 포함되지 않습니다.

## 비용 정책
- 기존 Cloudflare Workers AI 무료 할당량을 사용하는 경로를 유지합니다.
- 무료 한도 초과 시 유료 API로 자동 전환하지 않습니다.
- 자동 과금/유료 구독/카드 등록을 앱에서 유도하지 않습니다.
- MyMemory 서비스 한도와 이용 조건은 별도로 확인해야 합니다.

## 빌드 요구 사항
- Windows 11 x64
- Visual Studio 2022 Desktop development with C++
- CMake 3.24+
- Qt 6 MSVC 2022 x64 (Widgets, Multimedia, Network)
- CPU Edition 또는 NVIDIA Edition에 맞는 Sherpa-ONNX C API SDK
- NVIDIA Edition은 CUDA-enabled SDK와 호환되는 CUDA/cuDNN 런타임 필요

## 검증 상태
이 소스는 CPU/CUDA 공급자 선택과 CUDA 실패 시 CPU 재시도 코드를 포함합니다. 그러나 이 환경에는 Qt/MSVC 및 Sherpa-ONNX SDK가 없어 Windows EXE 빌드와 실제 RTX 5050 실행 검증은 수행하지 못했습니다. 성능 향상은 실제 장비에서 벤치마크한 뒤 판단해야 합니다.
