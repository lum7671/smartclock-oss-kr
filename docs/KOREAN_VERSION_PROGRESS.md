# SmartClock-OSS 한국어 버전 개발 진행 문서

시작일: 2026-12-04  
계획서: [KOREAN_VERSION_PLAN.md](KOREAN_VERSION_PLAN.md)

---

## 1. 단계별 진행 체크리스트

- [x] **Step 1**: 베이스라인 빌드 크기 확인 및 계획서(`KOREAN_VERSION_PLAN.md`)·진행문서(`KOREAN_VERSION_PROGRESS.md`) 작성
- [x] **Step 2**: 8×4×4 조합형 한글 폰트 생성기(`scripts/gen_kr_font.py`, `src/kr_font_data.h`) 및 렌더링 엔진(`src/kr_font.h`, `src/kr_font.cpp`) 구현
- [x] **Step 3**: 서울 시간대(`KST-9`) 및 한국어 기본 설정(`src/config.h`)·부팅/설정 화면(`src/main.cpp`) 적용
- [x] **Step 4**: 한국 기상청(KMA) 날씨 연동 구현 (`src/weather.cpp`: 동네예보 RSS + 선택적 초단기실황 + 도시 테이블 + LCC 격자 + 일출/일몰)
- [x] **Step 5**: 시계 화면 7종 한국어화 (`src/faces.cpp`) 및 호스트 페이스 프리뷰(`tests/face_preview`) 시각·픽셀 diff 검증
- [x] **Step 6**: 웹 설정 페이지(`web/index.html`) 완전 한국어화 및 서울 시간대·기상청 UI 추가
- [x] **Step 7**: 최종 빌드·안전 테스트(`run_safety_tests.py`)·프리뷰 테스트·`engrim`/`rtk gain` 마무리
- [x] **Step 8 (실기기 배포 및 스샷)**: `http://172.30.1.82/` OTA 업데이트 (`V1.3.2-kr.1`) 및 `docs/images/kr_*.png` 6종 스샷 생성·검수 완료

---

## 2. 플래시 및 RAM 사용량 추적

| 단계 | `firmware.bin` (B) | 한계 대비 (`516,096 B`) | 여유 (B) | `web/index.html.gz` (B) | RAM (B / %) |
|---|---:|---:|---:|---:|---:|
| 베이스라인 (`v1.3.2`) | 504,496 | 98% | 11,600 | 16,463 | 43,060 (52.6%) |
| Step 2 (한글 폰트 엔진) | 504,496 | 98% | 11,600 | 16,463 | 43,060 (52.6%) *(미링크 상태, `kr_font_data.h` 4,342 B 생성)* |
| Step 3 (기본 설정/부팅 화면) | 511,536 | 99% | 4,560 | 16,463 | 43,240 (52.8%) *(한글 폰트 실제 링크 포함 +7,040 B)* |
| Step 4 (기상청 날씨 연동) | 504,880 | 98% | 11,216 | 16,463 | 43,340 (52.9%) *(float math + mDNS 제거로 11.2 KB 확보)* |
| Step 5 (시계 화면 7종) | 504,688 | 98% | 11,408 | 16,463 | 43,336 (52.9%) *(프리뷰 28프레임 0-pixel diff PASS)* |
| Step 6 (웹 UI 한국어화) | 505,728 | 98% | 10,368 | 17,499 | 43,336 (52.9%) *(+1,036 B gzipped)* |
| Step 7 (최종 검증) | 505,728 | 98% | 10,368 | 17,499 | 43,336 (52.9%) *(pio run + safety_tests + face_preview PASS)* |

---

## 3. 개발 중 특이사항 및 트러블슈팅 로그

1. **[사전 검증] Open-Meteo `kma_seamless` 모델 중단**: 2026-03-31부로 Open-Meteo의 기상청 UM/LDPS/GDPS 모델 지원이 중단되어 `models=kma_seamless` 호출 시 `null`을 반환함. 따라서 기상청 공식 동네예보 RSS(`http://www.kma.go.kr/wid/queryDFS.jsp`)를 직접 연동하는 방식으로 설계 변경.
2. **[사전 검증] Open-Meteo 한글 지오코딩 한계**: `"서울"`, `"분당"`, `"제주"` 검색 시 결과 없음, `"부산"` 검색 시 충북 충주시 동량면 `부산`으로 오매칭됨. → `PROGMEM` 한국 주요 도시 좌표/격자 테이블 내장으로 해결.
3. **[환경] 호스트 Python Pillow 미설치**: 시스템 `python3`에 `PIL`이 없으므로 `run_face_preview.py` 실행 시 `uv run --with pillow python3 ...` 사용 필요. PlatformIO는 `uvx --from platformio pio run`으로 실행.
4. **[제약] 플래시 여유 11,600 B**: 베이스라인 `firmware.bin`이 `504,496 B`로 OTA 상한(`516,096 B`)까지 약 11.6 KB만 남음. 모든 추가 코드·데이터를 `PROGMEM` 최적화 및 경량 구현으로 유지해야 함.
5. **[트러블슈팅] `double` math 라이브러리 및 mDNS 제거 결정**: Step 4 초기 빌드에서 `latLonToKmaGrid`/`calcSunTimes`/`calcFeelsLike`가 `double` 초월함수를 호출해 `535,552 B`(상한 초과) 발생 → `float` 버전(`sinf`/`cosf`/`tanf`/`powf`/`acosf`/`floorf`) + LCC 상수 사전계산으로 `9,280 B` 절감(`526,272 B`). 이후 Step 5·6 여유 확보를 위해 기존 `docs/STATUS.md`에 명시된 1순위 레버인 `ESP8266mDNS` 제거(~19.9 KB 회수)를 적용하여 `504,880 B`(여유 `11,216 B`) 달성. 접속은 DHCP 호스트명(`smartclock-<chipid>`) 및 부팅 화면 IP로 안내.
6. **[트러블슈팅] `weather()` 최고/최저 텍스트 폭 및 `run_safety_tests.py` 주석 검사**: `sheet.png` 시각 검수에서 `"최고 24  최저 15"` 우측 끝이 240px 화면을 벗어나는 문제 발견 → `"최고24  최저15"` (`x=124`)로 조정. `run_safety_tests.py`가 소스 내 주석 문자열까지 검사하므로 금지 심볼명(`scanf`, `toFloat`)을 주석에서도 제거.
7. **[실기기 검증 (`172.30.1.82`)] OTA 및 KMA 라이브 동작**: `1.3.2-kr.1` OTA 성공(`recovery: false`, `heap: 25,808 B`, `heapLow: 24,440 B`), `tz=KST-9` / `city=성남` / `wxprovider=kma` 적용 후 기상청 동네예보 RSS 3일 예보(`맑음 12°C`) 정상 수신 확인.
8. **[실기기 발견 사항] 일출/일몰 오프셋**: 기존 v1.3.2 설정에 남아 있던 `timezone: 600`(+10h)이 `tz: "KST-9"` 적용 후에도 유지되어 `calcSunTimes()`가 1시간 늦은 `08:30`/`18:14`를 산출함. 추후 `localtime_r`/`gmtime_r` 차이로 실제 로컬 UTC 오프셋을 자동 산출하도록 개선 백로그에 추가.

---

## 4. 개선점 및 추가 개발사항 백로그

- [ ] 기상청 RSS에 없는 소도시(시/군/구 단위) 확장 또는 읍면동 격자 테이블 외부 JSON 업로드 지원 검토
- [ ] 공공데이터포털 초단기예보(`getUltraSrtFcst`) 연동 옵션 검토 (현재는 동네예보 RSS 3일 예보 + 선택적 초단기실황)
- [ ] 24×24 이상 대형 한글 폰트(날씨/클래식 화면 제목용) 플래시 여유 확보 시(예: mDNS 선택 비활성화 빌드 옵션) 검토
- [ ] 실제 ESP8266(SD Pro) 기기 플래싱 후 기상청 HTTP 응답 속도·메모리(heap) 실측 검증
- [ ] `calcSunTimes()`가 `cfg.timezoneMin` 대신 `localtime_r`/`gmtime_r` 기반 실제 로컬 UTC 오프셋을 사용하도록 개선 (`nightAuto` 일몰/일출 정확도 확보)
