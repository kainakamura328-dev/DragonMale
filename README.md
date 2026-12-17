# DragonMale Translate

Windows 11 x64용 C++20 / Qt 6 실시간 양방향 통역 프로그램 프로젝트입니다.

## 이번 업데이트 (0.2.0)
- 어두운 네이비/청록 계열의 전문 통역 콘솔 UI로 전면 개편
- 좌측 내비게이션, 상태 요약 카드, 언어 방향 선택, 원문/번역문 패널 구성
- 음성 출력 설정을 한 화면에서 조절하고 저장
- 예시 대화 표시 기능으로 화면 레이아웃을 즉시 시험 가능
- 연결 점검 버튼은 엔진 미연결 상태를 명확히 안내하며, 실제 통역이 작동하는 것처럼 가장하지 않음
- GitHub Actions에서 Windows x64 실행 파일을 자동 빌드하고 Qt 런타임을 함께 패키징

## 현재 구현된 기능
- Qt 기반 대시보드 UI
- 설정 저장 및 불러오기(QSettings)
- 언어 선택 및 기본 음성 설정 (Natural / 1.00x / Male / Context)
- 원 화자 특성 반영 및 자동 발화 속도 조절 설정 항목
- 예시 대화 표시 및 화면 초기화
- Windows x64 GitHub Actions 빌드 구성

## 아직 구현되지 않은 기능
실제 마이크 입력/출력, 스트리밍 STT, 번역 제공자, TTS, 화자 분리 및 음성 특성 변환,
TDLib 사용자 계정 연동, Telegram 네이티브 음성 메시지 송수신, 가상 오디오 장치,
브라우저 확장 및 클라우드 AI 총괄 에이전트는 후속 개발 대상입니다.
현재 버전은 UI 및 설정 동작을 시험하는 초기 버전입니다.

## GitHub에서 Windows EXE 만들기 (Visual Studio 설치 불필요)
1. GitHub에 새 저장소를 만들고 이 프로젝트의 모든 파일을 업로드합니다.
2. 저장소의 **Actions** 탭으로 이동합니다.
3. 왼쪽의 **Windows EXE build**를 선택합니다.
4. **Run workflow**를 누르고 기본 브랜치를 선택한 뒤 실행합니다.
5. 작업이 초록색 완료 표시가 되면 실행 항목 아래 **Artifacts**에서 `DragonMale-Translate-Windows-x64`를 다운로드합니다.
6. ZIP 압축을 풀고 폴더 안의 `DragonMale_Translate.exe`를 실행합니다. DLL 및 Qt 플랫폼 플러그인이 함께 있으므로 폴더 전체를 유지해야 합니다.

## 로컬 빌드 환경
- Windows 11 64-bit
- Visual Studio 2022 (Desktop development with C++)
- CMake 3.24+
- Qt 6.8.3 MSVC 2022 64-bit

```powershell
.\scripts\build_windows.ps1
```

## 기본 정책
- 무료 AI 서비스 우선
- 유료 API 자동 전환 및 자동 결제 금지
- 사용자 승인 없는 외부 음성 전송 금지
- 화자 음성 프로필 저장 및 유사화는 동의와 개인정보 보호 전제
- AI 서비스 장애 시 안전하게 중단하거나 검증된 무료 대체 경로 사용
