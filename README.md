# DragonMale Translate

Windows 11 x64용 C++20 / Qt 6 실시간 양방향 통역 프로그램 프로젝트입니다.

## 업데이트 0.5.0 — 로컬 음성인식(STT)

- Whisper.cpp v1.7.6 C++ 엔진을 앱에 통합
- 마이크 캡처를 종료한 뒤 **녹음 음성 문자 변환** 버튼으로 음성을 문자화
- 다국어 Whisper base 모델을 사용해 한국어/영어/일본어/중국어/독일어/프랑스어/스페인어/네덜란드어 및 자동 언어 감지 지원
- CPU 전용 추론, 최대 4개 스레드 사용으로 외장 GPU 불필요
- 모델 다운로드 버튼과 모델 경로 직접 선택 지원
- 인식된 원문은 대시보드에 표시하고 대화 기록에 로컬 저장
- 음성 데이터는 메모리에만 임시 보관하며 파일 저장/외부 전송하지 않음

## 첫 실행 — STT 모델 설치

1. 앱 실행 후 왼쪽 메뉴에서 **음성 및 화자**를 엽니다.
2. **모델 다운로드**를 누릅니다.
3. PowerShell 창에서 다국어 Whisper base 모델(약 150MB) 다운로드가 완료될 때까지 기다립니다.
4. 마이크를 시작하고 말한 다음 중지합니다.
5. **녹음 음성 문자 변환**을 누르면 원문이 대시보드에 표시됩니다.

자세한 시험 절차는 [docs/STT_TEST.md](docs/STT_TEST.md)를 참고하세요.

## 현재 실제 동작하도록 연결한 기능

- Qt 기반 대시보드 및 사이드바 5개 화면 전환
- 설정 저장/불러오기(QSettings)
- 대화 기록 조회/삭제 및 인식 텍스트 로컬 저장
- 마이크 장치 검색, 선택, 실시간 캡처 및 입력 레벨 모니터링
- 로컬 Whisper.cpp 음성인식
- GitHub Actions Windows x64 자동 빌드 및 Qt 런타임 패키징

## 아직 구현되지 않은 기능

- 번역 제공자(MT): STT 결과를 선택한 목표 언어로 번역하는 기능
- 스트리밍 STT/VAD 및 실시간 부분 자막
- TTS 및 화자 특성 기반 음성 변환
- 다중 화자 분리 및 화자별 프로필 관리
- 원본/번역 오디오 동기화 및 누적 지연 제어
- Telegram TDLib 사용자 계정 연동 및 네이티브 음성 메시지 송수신
- 가상 오디오 장치, 브라우저 확장 및 타 앱 연동

**중요:** 현재 버전은 음성을 문자로 인식하는 STT까지 구현합니다. 다른 언어로 번역하는 MT는 아직 연결되지 않았습니다. 번역 결과 칸은 미연결 상태를 명확히 표시합니다.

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
