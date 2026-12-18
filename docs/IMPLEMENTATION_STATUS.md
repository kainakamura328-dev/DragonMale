# 구현 상태 — 0.9.2

## 반영한 소스 변경
- Qt Widgets / Multimedia / Network 기반 UI와 오디오 캡처 구조 유지
- 로컬 Whisper.cpp 및 모델 파일 의존성 제거
- Cloudflare Workers AI Whisper Large-v3 Turbo REST 호출 추가
- WAV PCM16 mono 16 kHz 변환 및 base64 JSON 요청
- 마이크/PC 출력 각각 독립 버퍼링 및 VAD 기반 짧은 구간 추출
- VAD 구간별 STT 완료 후 MyMemory 온라인 번역
- 원문/번역문에 마이크와 PC 출력 출처 표시
- Cloudflare API Token을 Windows DPAPI로 암호화해 QSettings에 저장
- TTS UI 비활성화 및 음성생성 코드 연결 제외
- 자동 유료 fallback 없음

## 정확한 처리 방식과 한계
- Cloudflare 공식 모델 문서는 `@cf/openai/whisper-large-v3-turbo`를 Batch 모델로 분류합니다.
- 따라서 현재 코드는 진정한 WebSocket streaming이 아니라 0.55~3.0초 범위의 VAD 기반 구간 업로드입니다.
- 최소 1초 이상 확보 후 220ms 무음 구간을 찾으면 그 지점에서 구간을 마감합니다. 무음이 없으면 최대 3초까지 수집합니다.
- 각 구간의 STT 결과가 반환된 후 해당 구간을 MyMemory로 번역합니다.
- 번역은 녹음 종료를 기다리지 않지만, STT/번역 응답시간에 따라 대기열이 생길 수 있습니다.
- 마이크와 PC 출력은 캡처는 동시지만, 한 스케줄러가 구간을 꺼내고, 마이크와 PC 구간은 각각 별도 비동기 작업으로 STT/번역을 처리합니다.
- 현재는 서버가 반환하는 부분 단어(interim) 결과를 화면에 계속 갱신하지 않습니다.
- 자동 감지 언어는 MyMemory의 원문 언어 코드로 자동 매핑하지 못하므로 양방향 번역 시 입력 언어를 지정해야 합니다.

## 비용과 데이터 전송
- Workers AI Free 할당량은 공식 가격 문서 기준 하루 10,000 Neurons입니다.
- Whisper Large-v3 Turbo는 공식 모델 가격표 기준 약 46.63 Neurons/오디오 분입니다.
- Free 할당량 초과 시 Cloudflare 요청 오류를 표시하며 유료 서비스로 자동 전환하지 않습니다.
- 사용자는 Cloudflare 계정에 유료 Workers 플랜/결제수단이 연결되지 않았는지 확인해야 합니다. 앱은 계정 과금 설정을 제어할 수 없습니다.
- 음성 구간은 Cloudflare로, 인식된 텍스트는 MyMemory로 전송됩니다.

## 검증되지 않은 항목
- Windows MSVC/Qt 컴파일
- 실제 Cloudflare Account ID/API Token 인증
- Cloudflare Workers AI Free 계정의 해당 모델 접근 가능 여부
- 마이크/PC 오디오 장치별 실기기 캡처
- STT 정확도, 번역 정확도, 실제 지연시간
- 네트워크 단절/429/용량 부족 복구
- 장시간 동작 시 버퍼/대기열 관리

## 후속 개선이 필요한 항목
- Deepgram Nova-3 WebSocket interim streaming (무료 일일 할당량과 계정별 비용을 검증한 후에만 검토)
- 동일 오디오의 부분 transcript 안정화와 중복 수정
- 문맥 기반 semantic boundary detection
- 마이크/PC 두 스트림 병렬 요청 및 공정 스케줄링
- 대기열 상한, backpressure, 오래된 구간 폐기/재시도 정책
- 부분 번역 업데이트와 확정 번역 구분
- 다중 화자 분리, TTS, 앱별 PC 출력 캡처 (이번 버전 범위 밖)
