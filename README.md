# DragonMale Translate

Windows 11 x64용 C++20 / Qt 6 실시간 양방향 통역 프로그램 프로젝트입니다.

## 업데이트 0.8.0 — 마이크 + PC 시스템 오디오 동시 수집

- 마이크와 Windows 기본 출력 장치를 동시에 수집합니다.
- 마이크는 Qt Multimedia, PC 출력은 Windows WASAPI Loopback으로 각각 별도 캡처합니다.
- PC 출력에는 브라우저, 화상회의, 메신저 등 Windows 기본 출력 장치로 재생되는 소리가 포함됩니다.
- 두 입력을 별도로 Whisper 음성인식하고, 약 4초 구간마다 번역을 시작합니다. 녹음 종료를 기다리지 않고 원문과 번역문이 화면에 순차 표시됩니다.
- 양방향 번역을 위해 입력 언어와 출력 언어를 실제 대화 언어로 선택하세요. 입력 언어가 자동 감지이면 상대방 음성의 역방향 목표 언어를 결정할 수 없습니다.
- PC 출력 캡처는 기본 활성화되어 있으며 음성 및 화자 화면에서 끌 수 있습니다.
- PC 출력 캡처는 시스템 믹스 방식입니다. 여러 앱 소리가 동시에 재생되면 하나의 PC 출력 스트림에 섞입니다.

- Whisper.cpp v1.7.6 C++ 엔진을 앱에 통합
- 대시보드의 **동시 수집 시작** 버튼으로 두 오디오 입력의 수집·구간별 STT·문자 번역을 자동 진행
- 다국어 Whisper base 모델을 사용해 한국어/영어/일본어/중국어/독일어/프랑스어/스페인어/네덜란드어 및 자동 언어 감지 지원
- CPU 전용 추론, 최대 4개 스레드 사용으로 외장 GPU 불필요
- 모델 다운로드 버튼과 모델 경로 직접 선택 지원
- 인식된 원문은 대시보드에 표시하고 대화 기록에 로컬 저장
- 원본 음성은 메모리에 임시 보관하며 외부로 전송하지 않음. 번역을 위해 인식된 문자만 MyMemory로 전송

## 첫 실행 — STT 모델 설치

1. 처음 실행할 때 왼쪽 메뉴의 **음성 및 화자**에서 입력 마이크를 선택합니다.
2. **모델 다운로드**를 눌러 다국어 Whisper base 모델(약 150MB)을 설치합니다.
3. **통역 대시보드**로 돌아옵니다.
4. 입력 언어(내가 말하는 언어)와 출력 언어(상대방 언어)를 선택합니다.
5. 대시보드에서 **동시 수집 시작**을 누르고 마이크로 말하는 동시에 PC에서 상대방 음성을 재생합니다.
6. 약 4초 분량이 모일 때마다 STT와 문자 번역이 자동 진행되고, 결과가 두 패널에 순차 표시됩니다.
7. **수집 중지**를 누르면 마지막 1초 이상 남은 구간도 자동 처리됩니다.

자세한 시험 절차는 [docs/STT_TEST.md](docs/STT_TEST.md)를 참고하세요.

## 현재 실제 동작하도록 연결한 기능

- Qt 기반 대시보드 및 사이드바 5개 화면 전환
- 설정 저장/불러오기(QSettings)
- 대화 기록 조회/삭제 및 인식 텍스트 로컬 저장
- 마이크 장치 검색/선택 및 실시간 입력 레벨 모니터링
- WASAPI Loopback을 통한 Windows 기본 출력 오디오 동시 캡처
- 마이크/PC 출력 별도 버퍼링 및 4초 구간별 자동 Whisper 음성인식
- 마이크→출력 언어, PC 출력→입력 언어의 역방향 번역
- MyMemory 무료 온라인 문자 번역 및 출처별 실시간 구간 결과 표시
- GitHub Actions Windows x64 자동 빌드 및 Qt 런타임 패키징

## 아직 구현되지 않은 기능

- 음성 출력(TTS) 및 화자 특성 기반 음성 변환
- VAD/의미 단위 동적 분할, 토큰 단위 스트리밍 STT/번역 및 문맥 기반 부분 수정
- 앱별로 분리된 PC 출력 오디오 캡처
- 다중 화자 분리 및 화자별 프로필 관리
- 원본/번역 오디오 동기화 및 누적 지연 제어
- Telegram TDLib 사용자 계정 연동 및 네이티브 음성 메시지 송수신
- 가상 오디오 장치, 브라우저 확장 및 타 앱 연동

**현재 번역 흐름:** 마이크와 PC 출력 음성은 각각 약 4초 구간으로 나누어 Whisper가 PC 내부에서 인식합니다. 각 구간의 인식이 끝나면 해당 문자만 MyMemory 무료 온라인 번역 서비스로 전송하며, 이 작업은 녹음 중에도 진행됩니다. 원본 음성 자체는 외부로 보내지 않습니다. MyMemory는 무료 공개 서비스이며 이용량·가용성 제한이 있을 수 있습니다. 유료 서비스로 자동 전환하지 않습니다.

## GitHub에서 Windows EXE 만들기 (Visual Studio 설치 불필요)

1. GitHub 저장소에 이 프로젝트의 모든 파일을 업로드합니다.
2. 저장소의 **Actions** 탭으로 이동합니다.
3. **Windows EXE build**를 선택하고 **Run workflow**를 실행합니다.
4. 성공하면 **Artifacts**에서 `DragonMale-Translate-Windows-x64`를 다운로드합니다.
5. ZIP 압축을 풀고 폴더 안의 `DragonMale_Translate.exe`를 실행합니다.
6. `dist` 폴더 구조를 유지하세요. Qt DLL과 `scripts/download_stt_model.ps1`이 필요합니다.

## 로컬 빌드 환경

- Windows 11 64-bit
- Visual Studio 2022 (Desktop development with C++)
- CMake 3.24+
- Qt 6.8.3 MSVC 2022 64-bit + Qt Multimedia
- CMake 빌드 시 인터넷 연결 필요(Whisper.cpp 소스 다운로드)

```powershell
.\scripts\build_windows.ps1
```

## 기본 정책

- STT는 Whisper.cpp 로컬 CPU 추론을 사용하며 음성 원본을 외부로 보내지 않음
- 인식된 텍스트는 대화 기록에 로컬 저장
- 무료 AI 서비스 우선
- 유료 API 자동 전환 및 자동 결제 금지
- 사용자 승인 없는 외부 음성/메시지 전송 금지
- 화자 음성 프로필 저장 및 유사화는 동의와 개인정보 보호 전제
- AI 서비스 장애 시 안전하게 중단하거나 검증된 무료 대체 경로 사용


## Translation in 0.8.0
Both the microphone and the Windows default playback mix are captured independently. Whisper processes approximately four-second chunks locally while capture continues. Each recognized chunk is translated before the recording session ends; the microphone stream uses the selected input-to-output direction and PC playback uses the reverse direction. This is fixed-window chunking, not semantic/VAD segmentation. Recognized text is sent to the free MyMemory online translation endpoint. The translation service may impose availability or usage limits; this build does not switch to a paid service. Do not send sensitive text. If translation fails, the recognized source text is retained.

## PC output capture notes
WASAPI Loopback captures the Windows default render endpoint mix, not individual applications. Other applications playing audio may be included. DRM-protected audio, exclusive-mode playback, per-app output routing, or driver limitations can prevent capture. Use headphones to reduce the chance that the microphone also picks up speaker output, and obtain consent before capturing a conversation.
