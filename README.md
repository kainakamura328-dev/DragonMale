# DragonMale Translate

Windows 11용 C++20 / Qt 6 실시간 양방향 통역 프로그램의 초기 프로젝트입니다.

## 현재 포함된 기능
- Qt 기반 대시보드 UI
- 설정 저장 및 불러오기(QSettings)
- Natural / 1.00x / Male / Context 기본 음성 설정
- 화자 특성 반영 및 자동 발화 속도 조절 설정
- AI 제공자, 오디오 엔진, Telegram 어댑터 인터페이스
- 무료 서비스 우선 및 유료 자동 전환 금지 정책 안내

## 아직 구현되지 않은 기능
STT, 번역, TTS, 화자 분리, 음성 유사화, TDLib 사용자 계정 연동,
Telegram 네이티브 음성 메시지 송신, 가상 오디오 장치, 브라우저 확장,
실시간 스트리밍 및 실제 AI 제공자 연결은 후속 구현과 검증이 필요합니다.
이 프로젝트는 해당 기능을 완료했다고 주장하지 않습니다.

## 개발 환경
- Windows 11 64-bit
- Visual Studio 2022 (Desktop development with C++)
- CMake 3.24+
- Qt 6.4+
- C++20

## 빌드
Qt 6와 CMake가 설치된 개발자 명령 프롬프트에서:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

실행 파일은 보통 `build\\Release\\DragonMale_Translate.exe`에 생성됩니다.
Qt 런타임 배포는 별도로 `windeployqt`를 실행해야 합니다.

## 기본 정책
- 무료 AI 서비스 우선
- 유료 API 자동 전환 및 자동 결제 금지
- 사용자 승인 없는 외부 음성 전송 금지
- 화자 음성 프로필 저장 및 유사화는 동의와 개인정보 보호 전제
- AI 서비스 장애 시 안전하게 중단하거나 검증된 무료 대체 경로 사용

## Windows용 EXE 빌드

이 프로젝트는 Qt 6 기반이므로 Windows 실행 파일은 Windows x64 + MSVC 2022 + Qt 6 MSVC 2022 64-bit 환경에서 빌드해야 합니다.

1. Visual Studio 2022에서 **Desktop development with C++** 워크로드와 CMake 도구를 설치합니다.
2. Qt 온라인 설치 프로그램에서 Qt 6의 **MSVC 2022 64-bit** 구성요소를 설치합니다.
3. PowerShell에서 프로젝트 폴더로 이동해 다음을 실행합니다.

```powershell
.\scripts\build_windows.ps1
```

빌드 및 Qt 런타임 배포가 성공하면 `dist` 폴더에 실행 파일과 필요한 Qt DLL이 생성됩니다. 다른 PC에서 시험할 때는 `DragonMale_Translate.exe`만이 아니라 `dist` 폴더 전체를 전달해야 합니다.

### GitHub Actions 자동 빌드

저장소를 GitHub에 올리면 `.github/workflows/windows-build.yml`이 Windows x64 빌드를 수행합니다. GitHub 저장소의 **Actions → Windows EXE build → Run workflow**에서 수동 실행할 수 있으며, 완료 후 `DragonMale-Translate-Windows-x64` 아티팩트를 내려받을 수 있습니다.

> 현재 프로그램은 UI와 설정 저장을 확인하기 위한 초기 버전입니다. 실제 마이크 입력, STT, 번역, TTS, Telegram 음성 메시지 송수신은 아직 구현되지 않았습니다.
