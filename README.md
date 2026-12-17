# DragonMale Translate

Windows 11 x64용 C++20 / Qt 6 실시간 양방향 통역 프로그램 프로젝트입니다.

## 업데이트 0.3.0 — 실제 마이크 입력

- Windows 오디오 입력 장치 열거 및 기본 마이크 자동 선택
- 사용자가 마이크 장치를 선택하고 새로고침할 수 있음
- 마이크 시작/중지 및 캡처 시간 표시
- 16 kHz / mono / Int16 입력이 지원되면 이를 우선 사용
- 입력 레벨 미터와 수신 데이터 용량 표시
- 마이크 데이터는 현재 입력 레벨 측정에만 사용하며 파일 저장이나 네트워크 전송을 하지 않음
- Qt Multimedia를 Windows 자동 빌드에 포함

## 현재 실제 동작하는 기능

- Qt 기반 대시보드 및 언어/음성 설정 UI
- 설정 저장 및 불러오기(QSettings)
- 예시 대화 표시 및 화면 초기화
- 마이크 장치 검색, 선택, 실시간 캡처, 입력 레벨 모니터링
- GitHub Actions를 통한 Windows x64 자동 빌드 및 Qt 런타임 패키징

## 아직 구현되지 않은 기능

- 스트리밍 STT(음성 인식) 및 음성 구간 감지(VAD)
- 번역 제공자 및 클라우드 총괄 에이전트
- TTS 및 화자 특성 기반 음성 변환
- 다중 화자 분리, 화자별 프로필 관리, 끼어들기/중단 제어
- 원본/번역 오디오 동기화 및 누적 지연 제어
- Telegram TDLib 사용자 계정 연동 및 네이티브 음성 메시지 송수신
- 가상 오디오 장치, 브라우저 확장 및 타 앱 연동

마이크 입력 모니터는 STT가 아닙니다. 현재는 마이크 오디오를 인식하거나 번역하지 않습니다. 캡처된 음성 데이터는 앱 내부 레벨 측정 후 폐기되며 저장/전송되지 않습니다.

## GitHub에서 Windows EXE 만들기 (Visual Studio 설치 불필요)

1. GitHub에 저장소를 만들고 이 프로젝트의 모든 파일을 업로드합니다.
2. 저장소의 **Actions** 탭으로 이동합니다.
3. 왼쪽의 **Windows EXE build**를 선택합니다.
4. **Run workflow**를 눌러 기본 브랜치에서 실행합니다.
5. 작업이 성공하면 **Artifacts**에서 `DragonMale-Translate-Windows-x64`를 다운로드합니다.
6. ZIP 압축을 풀고 폴더 안의 `DragonMale_Translate.exe`를 실행합니다. Qt DLL과 플랫폼 플러그인이 함께 있으므로 폴더 전체를 유지해야 합니다.

## 로컬 빌드 환경

- Windows 11 64-bit
- Visual Studio 2022 (Desktop development with C++)
- CMake 3.24+
- Qt 6.8.3 MSVC 2022 64-bit + Qt Multimedia

```powershell
.\scripts\build_windows.ps1
```

## 기본 정책

- 무료 AI 서비스 우선
- 유료 API 자동 전환 및 자동 결제 금지
- 사용자 승인 없는 외부 음성 전송 금지
- 화자 음성 프로필 저장 및 유사화는 동의와 개인정보 보호 전제
- AI 서비스 장애 시 안전하게 중단하거나 검증된 무료 대체 경로 사용
