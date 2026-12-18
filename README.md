# DragonMale Translate — v0.10.0

Windows 11 x64 / C++20 / Qt 6.4+ 실시간 양방향 **문자 통역** 프로젝트입니다.
이번 버전은 음성생성(TTS)을 포함하지 않습니다.

## v0.10.0 — 2-Track 기반 작업

이번 소스에는 Sherpa-ONNX 온라인 스트리밍 C API 어댑터와 선택적 CMake 연결 옵션이 추가되었습니다. 단, 이 어댑터는 아직 마이크/PC 오디오 캡처와 자막 UI에 연결되지 않았으며, 한국어·영어 모델 파일과 Sherpa-ONNX SDK도 포함되어 있지 않습니다. 따라서 현재 실행 경로는 여전히 Cloudflare Whisper 구간 인식 + MyMemory 문자 번역입니다. Cerebras 및 CosyVoice 2도 아직 연결되지 않았습니다.

자세한 구현 경계와 다음 작업은 `docs/IMPLEMENTATION_STATUS.md`, 목표 파이프라인은 `docs/DUAL_TRACK_ARCHITECTURE.md`를 참조하세요.

Sherpa-ONNX SDK를 준비한 뒤 CMake 구성 시 `-DSHERPA_ONNX_ROOT=<SDK 경로>`를 지정하면 어댑터를 빌드 대상으로 포함합니다. 모델 디렉터리는 `encoder.onnx`, `decoder.onnx`, `joiner.onnx`, `tokens.txt`를 포함하는 호환 streaming transducer 패키지여야 합니다.

## v0.9.1 변경 사항

- 기존 대시보드와 Qt 오디오 입력, WASAPI 시스템 오디오 캡처를 유지했습니다.
- 로컬 Whisper 모델과 150MB 모델 다운로드 절차를 제거했습니다.
- Cloudflare Workers AI `@cf/openai/whisper-large-v3-turbo` 온라인 STT를 연결했습니다.
- 마이크와 PC 시스템 믹스를 별도 버퍼로 수집하고 독립적으로 인식·번역합니다.
- 20ms 프레임 RMS 기반 VAD를 적용해 220ms 이상 무음 구간을 우선 경계로 사용하고, 최대 3초 구간으로 나눕니다.
- 인식된 음성 구간은 MyMemory 무료 온라인 번역으로 전달하고 원문/번역문 패널에 구분해 표시합니다.
- Windows DPAPI로 Cloudflare API Token을 현재 Windows 사용자 계정에 묶어 암호화해 설정에 저장합니다.
- TTS 관련 UI는 비활성화했습니다. 이번 버전에는 음성 생성/재생 기능이 없습니다.
- 어떤 경우에도 유료 STT/번역 서비스로 자동 전환하지 않습니다.

## 반드시 알아야 할 실시간 처리 한계

Cloudflare의 Whisper Large-v3 Turbo 모델은 공식 모델 카탈로그에서 **Batch** 방식으로 분류됩니다. 따라서 이 버전은 음성 데이터를 짧은 WAV 구간으로 잘라 반복 전송하는 near-real-time 방식이며, 단어가 생성되는 즉시 서버에서 interim transcript가 오는 진정한 WebSocket streaming은 아닙니다.

현재 구현은 VAD가 무음 경계를 찾으면 그 구간을 전송하고, 무음 경계가 없으면 최대 3초 분량을 모은 뒤 전송합니다. 따라서 인식 결과가 발화 도중 부분 글자 단위로 계속 바뀌어 표시되는 것은 보장하지 않습니다. 네트워크, Cloudflare 추론시간, MyMemory 응답시간에 따라 지연이 달라집니다.

또한 현재 번역은 STT가 완료된 VAD 구간 단위로 시작합니다. 이는 문장 전체 녹음 종료를 기다리는 방식은 아니지만, 번역 모델이 문맥을 평가해 의미 단위 경계를 스스로 추론하는 고급 semantic streaming과 동일하지는 않습니다. 실제 대화에서 VAD 경계/번역 품질을 시험한 후 추가 조정이 필요합니다.

## Cloudflare 연결 준비

1. Cloudflare 계정에서 Workers AI를 활성화합니다.
2. Workers AI를 사용할 수 있는 API Token을 생성합니다.
3. Cloudflare 계정 ID를 확인합니다.
4. 앱의 **음성 및 화자** 화면에서 Account ID와 API Token을 입력합니다.
5. 설정 저장 후 대시보드에서 언어를 지정하고 **동시 수집 시작**을 누릅니다.

**비용 정책:** Cloudflare Workers AI Free에는 현재 일일 10,000 Neurons 무료 할당량이 있으며, Whisper Large-v3 Turbo는 약 46.63 Neurons/오디오 분으로 안내되어 있습니다. 단순 환산 시 하루 약 214분의 오디오 처리량이지만, 계정 상태·서비스 정책·모델별 사용량에 따라 달라질 수 있습니다. Free 할당량을 초과하면 요청이 실패해야 하며, 앱은 유료 제공자로 전환하지 않습니다. 반드시 Cloudflare 계정이 Free 상태이고 결제수단/유료 Workers 플랜이 설정되지 않았는지 사용자가 직접 확인해야 합니다. 앱은 Cloudflare 계정의 결제 설정을 잠그거나 확인할 수 없습니다.

Cloudflare 공식 자료:
- 모델: https://developers.cloudflare.com/workers-ai/models/whisper-large-v3-turbo/
- 가격/무료 할당량: https://developers.cloudflare.com/workers-ai/platform/pricing/

## 언어 방향

- 입력 언어: 마이크로 말하는 언어
- 출력 언어: PC에서 들리는 상대방의 언어
- 마이크: 입력 언어 → 출력 언어
- PC 시스템 오디오: 출력 언어 → 입력 언어
- 입력 언어를 `자동 감지`로 선택하면 현재 MyMemory 역방향 번역에 필요한 원문 언어 코드가 없어 마이크 번역이 실행되지 않습니다. 양방향 번역은 실제 입력 언어를 선택하세요.

## 캡처 범위와 개인정보

- 마이크는 선택한 Windows 입력 장치에서 수집합니다.
- PC 오디오는 Windows 기본 재생 장치의 WASAPI Loopback 시스템 믹스입니다. 개별 앱별로 분리되지 않습니다.
- 음성 구간 WAV 데이터는 Cloudflare Workers AI로 전송됩니다.
- 인식된 텍스트는 MyMemory 번역 서비스로 전송됩니다.
- 민감한 대화는 전송하지 마세요. 대화 참여자에게 녹음/전송 사실을 알리고 동의를 받으세요.
- API Token은 Windows DPAPI로 암호화되어 현재 Windows 사용자 프로필에서만 복호화할 수 있습니다.

## 빌드

요구 사항:
- Windows 11 x64
- Visual Studio 2022 Desktop development with C++
- CMake 3.24+
- Qt 6.4+ MSVC 2022 64-bit, Widgets / Multimedia / Network

PowerShell에서 프로젝트 폴더의 `scripts/build_windows.ps1` 실행:
```powershell
.\scripts\build_windows.ps1
```

빌드 결과는 `dist` 폴더에 생성됩니다. `dist` 폴더 전체를 함께 보관해야 합니다.

## 검증 상태

소스 수정은 v0.9.1으로 반영했지만, 이 작업 환경에서는 Windows Qt/MSVC 빌드와 실제 마이크/PC 오디오 시험을 수행하지 못했습니다. 따라서 EXE 실행 성공, Cloudflare 계정 연결 성공, 실제 지연시간 및 번역 정확도는 아직 검증되지 않았습니다.


## Sherpa-ONNX real-time local captions (v0.10.0)

To enable local partial captions, build with the Windows Sherpa-ONNX C API SDK using `-DSHERPA_ONNX_ROOT=<sdk-folder>`. Place language-specific online transducer models next to the executable:

```text
models/sherpa-onnx/ko/encoder.onnx
models/sherpa-onnx/ko/decoder.onnx
models/sherpa-onnx/ko/joiner.onnx
models/sherpa-onnx/ko/tokens.txt
models/sherpa-onnx/en/encoder.onnx
models/sherpa-onnx/en/decoder.onnx
models/sherpa-onnx/en/joiner.onnx
models/sherpa-onnx/en/tokens.txt
```

Create additional language folders for other configured languages. The microphone uses the selected input language folder; PC loopback uses the selected partner/output language folder. The source archive does not include third-party model weights or DLLs. Cloudflare credentials remain necessary for the existing online final-recognition and translation path.
