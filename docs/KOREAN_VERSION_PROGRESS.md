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

---

## v1.3.2-kr.2 개선 작업 (2026-12-04)

### 1. 기상청 실시간 관측 + 어제 대비 기온 비교 + 공식 일출/일몰
- [x] 원인 규명: 기존 `queryDFS.jsp`는 3시간 단기예보 슬롯(`seq=0`, 예: 11~12시대 조회 시 `15시` 최고기온 `12℃`)을 반환하므로 현재 실황과 차이 발생
- [x] 기상청 `current-weather.do?code=<10자리 행정동코드>&unit=m%2Fs` (API 키 불필요, 평문 HTTP ~5.3KB) 연동
  - 10분 단위 실황 기온(`tmp`), 기상청 공식 체감온도(`chill`), 어제 대비 문구(`w-txt`, 예: `어제보다 1도 낮아요` / `어제와 기온이 같아요`), 실황 습도(`ic-hm`), 실황 풍속(`ic-wind`), 한국천문연구원 공식 일출/일몰(`sunrise`/`sunset`) 스트리밍 파싱
  - 40개 주요 도시 행정동코드 `KR_CITIES` PROGMEM 테이블 추가 및 전 도시 실시간 검증 완료
  - 기존 삼각함수 일출몰/체감온도 근사 함수(`calcSunTimes`, `calcFeelsLike`, `acosf`, `expf`) 제거로 플래시 ~2KB 회수
  - `Weather::tempDiff` 필드 추가, `/status` JSON `weather.diff` 노출, 커스텀 페이스 `{diff}` 플레이스홀더 지원
- [x] 실기기(`http://172.30.1.82/`) 검증: `성남` 기준 실황 `9.4°C`, 체감 `9.1°C`, `어제보다 1도 낮아요`, 일출 `07:30` / 일몰 `17:13`, free heap `26,016 B` 확인

### 2. 이중 한글 비트맵 폰트 업그레이드 (`샘물고딕` 16×16 + `샘물` 24×24)
- [x] `fonts/Font/샘물고딕.fnt` (16×16, Font 2 슬롯): 기존 `han_sans.fnt`(4,342 B)보다 선명한 2px 고딕 스트로크이면서도 bbox 패킹 시 `3,656 B`로 오히려 686 B 절감
- [x] `fonts/Font24/샘물.hfn` (24×24, Font 4 슬롯): HFN 헤더·벌조합 테이블(`KR24_JUNG_GROUP`, `KR24_TRIPLES`) 파싱 및 현대 한글 19/21/27 자모(`191`개 글리프) 추출, 3바이트 bbox 패킹으로 `3,864 B` (총 한글 폰트 데이터 `7,520 B`)
- [x] `src/kr_font.cpp`: `krCompose24()` 및 `drawHangul24()` 구현, Font 4(26px 영문/숫자)와 높이·비율이 일치하는 24×24 한글 렌더링 적용

### 3. 시계 페이스 레이아웃 개선 & 웹 UI 반영
- [x] `classic`: 24×24 날짜(`10월 5일`) 적용 및 하단 어제 대비 기온 문구 표시
- [x] `weather`: 24×24 날씨 설명(`구름 많음` 등) + 바로 아래 `어제보다 1도 낮아요` 표시, 겹침 없이 `체감 / 습도 / 풍속` 배치
- [x] `forecast`, `flip`, `syncScreen`, 플레이스홀더 제목에 24×24 한글 적용
- [x] `web/index.html`: 개요 날씨 타일 부제목에 `s.weather.diff` 추가

### 4. 빌드·테스트·실기기 배포
- [x] `uvx --from platformio pio run`: `firmware.bin` = `508,976 B` (한도 `516,096 B`, 여유 `7,120 B`), RAM `43,396 B` (53.0%)
- [x] `python3 tests/run_safety_tests.py`: PASS
- [x] `uv run --with pillow python3 tests/face_preview/run_face_preview.py`: PASS (8개 증분 리드로우 모두 0픽셀 차이)
- [x] `http://172.30.1.82/` OTA 업데이트 (`V1.3.2-kr.2`) 및 스크린샷([kr_faces.png](images/kr_faces.png), [kr_settings-overview.png](images/kr_settings-overview.png)) 갱신 완료

---

## v1.3.2-kr.3 개선 작업 (2026-12-04)

### 1. 위경도 기반 기상청 읍·면·동 정밀 매칭 + 브라우저 "현재 위치" 버튼
- [x] `src/weather.cpp`: `lookupKmaDongByCoord()` 구현 — 위도/경도 입력 시 `http://www.weather.go.kr/w/rest/zone/find/dong.do`로 정확한 10자리 행정동코드·격자·동 이름(예: `37.4112, 127.1288` → `야탑1동`, `4113562000`, `nx=63, ny=123`)을 조회하고 `cfg.dongCode`에 캐시 (`src/config.h` `/config.json` 저장)
- [x] `src/main.cpp`: 인증된 `POST /api/weather/locate` 추가 (`ip-api.com` 평문 HTTP 기반 대략 위치 반환)
- [x] `web/index.html`: 도시/위경도 입력란 옆 `현재 위치` 버튼 추가 — HTTPS/localhost 보안 컨텍스트에서는 브라우저 GPS(`navigator.geolocation`)를 사용하고, 평문 HTTP LAN 접속 시 자동으로 `/api/weather/locate` IP 대략 위치로 폴백 + 안내 문구 표시

### 2. 기상청 10분 갱신 주기 + 시계 화면 `N분전 갱신됨` 표시
- [x] `src/main.cpp`: 기상청(`kma`) 자동 갱신 주기를 15분 → **10분**(실황 갱신 주기에 맞춤)으로 단축 (`openmeteo`는 15분 유지, 실패 시 1분 후 재시도)
- [x] `src/faces.cpp`: 날씨 페이스(`face_1_weather`) 우측 상단 날짜(`10/5(월)`) 아래(`y=33`)에 `방금 갱신됨` / `N분전 갱신됨` / `N시간전 갱신` 표시 추가 및 커스텀 페이스 `{wxage}` 지원

### 3. 빌드·테스트·실기기 검증
- [x] `uvx --from platformio pio run`: `firmware.bin` = `512,576 B` (한도 `516,096 B`, 여유 `3,520 B`), RAM `43,572 B` (53.2%)
- [x] `python3 tests/run_safety_tests.py`: PASS
- [x] `uv run --with pillow python3 tests/face_preview/run_face_preview.py`: PASS (8개 증분 리드로우 0픽셀 차이)
- [x] 실기기(`http://172.30.1.82/`) `V1.3.2-kr.3` OTA 배포 및 `37.4112, 127.1288` → `야탑1동` 실시간 관측(`6.2°C`, 체감 `5.2°C`, `어제보다 4도 낮아요`) 확인
- [x] 스크린샷([kr_faces.png](images/kr_faces.png), [kr_settings-overview.png](images/kr_settings-overview.png), [kr_settings-weather.png](images/kr_settings-weather.png)) 갱신 완료

---

## v1.3.2-kr.4 개선 작업 (2026-12-04)

### 1. 미세먼지(PM10) / 초미세먼지(PM2.5) 파싱 및 표시
- [x] `src/weather.cpp`: 기존 기상청 `current-weather.do` 스트리밍 파서에서 `air-lvv-wrap air-lvv-<0..4>` 등급과 농도를 추가 HTTP 요청·API 키 없이 함께 파싱 (`pm10`, `pm10Grade`, `pm25`, `pm25Grade`)
- [x] `src/faces.cpp`: 등급별 색상(좋음 파랑 · 보통 초록 · 나쁨 주황 · 매우나쁨 빨강)으로
  - **날씨 페이스**: `어제보다 N도 낮아요` 아래에 `●미세 보통 ●초미세 보통` 한 줄 요약 표시
  - **클래식 페이스**: 날씨 설명 오른쪽에 PM10/PM2.5 색상 점 2개 표시
  - 커스텀 페이스 `{pm10}`, `{pm25}`, `{pm10txt}`, `{pm25txt}` 지원
- [x] `web/index.html`: 상태 개요 날씨 타일에 `미세 <등급> · 초미세 <등급>` 표시

### 2. 빌드·테스트·실기기 검증
- [x] `uvx --from platformio pio run`: `firmware.bin` = `514,320 B` (한도 `516,096 B`, 여유 `1,776 B`), RAM `43,740 B` (53.4%)
- [x] `python3 tests/run_safety_tests.py`: PASS
- [x] `uv run --with pillow python3 tests/face_preview/run_face_preview.py`: PASS (`0`픽셀 차이, `매우나쁨` 최장 문자열 겹침 없음 확인)
- [x] 실기기(`http://172.30.1.82/`) `V1.3.2-kr.4` OTA 배포 및 `야탑1동` `pm10: 41 (보통)`, `pm25: 33 (보통)` 수신 확인
- [x] 스크린샷([kr_faces.png](images/kr_faces.png), [kr_settings-overview.png](images/kr_settings-overview.png)) 갱신 완료

---

## v1.3.2-kr.5 개선 작업 (2026-12-04)

### 1. 달리기 날씨 전용 페이스 (`FACE_RUNNING`, 7번 화면) 추가
- [x] 기상청/공공데이터포털에 공식 '달리기 지수' API가 부재함을 확인 후, 기존 10분 실황(`current-weather.do` 체감온도·습도·풍속·1시간강수량 `rn-hr1`·PM10/PM2.5)과 당일 3시간 예보(`queryDFS.jsp`)를 조합한 자체 달리기 지수 산출(`0~100점`, 4단계 등급: `안 좋음` / `별로 안 좋음` / `좋음` / `최적`) 구현 (`src/weather.h`, `src/weather.cpp`)
- [x] 당일 3시간 슬롯(`06~24시`) 중 최적 시간대(`최적 시간 HH~HH시` / `추천 시간 HH~HH시`) 또는 악천후 시 `"오늘은 달리기 안좋아요."` 배너 표시
- [x] 플래시 예산 확보: `Config::load()`/`Config::save()`를 `src/main.cpp`로 아웃라인화하고 `String` 기반 JSON 직렬화·역직렬화로 `fs::File` ArduinoJson 템플릿을 제거하여 ~5.2 KB 회수 (`src/config.h`, `src/main.cpp`, `src/faces.cpp`)
- [x] `FACE_RUNNING` 전용 러너 원형 게이지 아이콘(등급별 색상, `최적` 속도선, `안 좋음` 사선), 상단 날짜/시각 + `N분전 갱신됨`, 하단 2×2 세부 지표(`체감`, `습도`, `바람`, `강수`) 및 미세/초미세먼지 요약 구현 (`src/faces.cpp`, `src/faces.h`, `src/integrations.cpp`)
- [x] 웹 UI(`web/index.html`)에 `달리기` 페이스 카드·전환 칩(`faceMask = 0xff`) 및 상태 개요 요약 추가, `/status` JSON에 `pop`, `runScore`, `runGrade`, `runBestHour`, `runBestScore` 노출

### 2. 빌드·테스트·시각 검수
- [x] `uvx --from platformio pio run`: `firmware.bin` = `514,656 B` (한도 `516,096 B`, 여유 `1,440 B`), RAM `44,084 B` (53.8%)
- [x] `python3 tests/run_safety_tests.py`: PASS
- [x] `uv run --with pillow python3 tests/face_preview/run_face_preview.py`: PASS (`0`픽셀 차이, `variant_running_optimal`/`good`/`fair`/`bad` 4종 시각 검수 완료)
- [x] 실기기(`http://172.30.1.82/`) `V1.3.2-kr.5` OTA 배포 성공 (`recovery: false`, `heap: 25,392 B`, `heapLow: 24,432 B`, `야탑1동` `runScore: 92`, `runGrade: 3 (최적)`, `runBestHour: 18 (15~18시)`)

---

## v1.3.2-kr.6 개선 작업 (2026-12-04)

### 1. 기상청 스트림 조기 종료 버그 수정 + 미세·초미세먼지 달리기 지수 반영 강화
- [x] **원인 규명**: `current-weather.do` 응답에 빈 줄(`\n`)이 연속으로 포함되어 `readBytesUntil('\n', ...)`가 `0`을 반환할 때 다음 TCP 패킷이 아직 도착하지 않으면(`!n && !s.available()`) 루프가 조기 종료되어 하단의 `(PM2.5)`·`(PM10)` 파싱이 누락되는 현상 확인 (`src/weather.cpp`)
- [x] `fetchKmaCurrent()`(384 B 버퍼, 8초 데드라인)와 `fetchKma()`(10초 데드라인) 스트림 루프를 `if (!s.available()) { delay(1); continue; }` + `if (!n) continue;` 방식으로 수정하여 빈 줄/TCP 세그먼트 경계에서도 끝까지 파싱되도록 개선
- [x] `calcRunScore()` 미세먼지/초미세먼지(`max(pm10Grade, pm25Grade)`) 페널티 강화:
  - `좋음(1)`: `0` / `보통(2)`: `-12` / `나쁨(3)`: `-65` 및 최대 `35점` 상한(`안 좋음` 강제, `"오늘은 달리기 안좋아요."`) / `매우나쁨(4)`: `-85` 및 최대 `15점` 상한(`안 좋음` 강제)
- [x] 빌드·테스트·실기기(`http://172.30.1.82/`) 검증:
  - `firmware.bin` = `514,816 B` (여유 `1,280 B`), RAM `44,084 B` (53.8%)
  - `run_safety_tests.py`: PASS, `run_face_preview.py`: PASS (`0`픽셀 차이)
  - 실기기 `V1.3.2-kr.6` OTA 배포 후 `야탑1동` `pm10: 45 (보통)`, `pm25: 30 (보통)` 정상 수신 및 `runScore: 81`, `runGrade: 2 (좋음)`, `runBestHour: 18 (15~18시)` 반영 확인

---

## v1.3.2-kr.7 개선 작업 (2026-12-04)

### 1. 달리기 날씨 사용자 설정 (`달리기 날씨 설정`) 및 플래시 예산 확보
- [x] **플래시 예산 회수**: `src/weather.cpp`의 `latLonToKmaGrid()`에서 `powf`/`tanf` 호출을 한반도 영역(`31~41°N, 123~133°E`) 4차 호너(Horner) 다항식 근사로 대체(6,400격자 오차 0)하여 ~3.2 KB 회수
- [x] **설정 구조체 및 API 확장** (`src/config.h`, `src/main.cpp`): `runUseFeels`(`runfeels`), `runMinTemp`(`runmin`), `runOptMin`(`runoptmin`), `runOptMax`(`runoptmax`), `runMaxTemp`(`runmax`), `runWindMax`(`runwind`) 및 원자적 일괄 저장 키 `runcfg` 추가, 저장 즉시 `recalcRunningIndex()`로 `FACE_RUNNING` 즉시 재계산
- [x] **달리기 지수 파라미터화** (`src/weather.cpp`, `src/faces.cpp`): 비·눈 및 미세/초미세먼지 `나쁨` 이상은 항상 `안 좋음`으로 유지하고, 온도·체감온도·풍속·습도 구간을 사용자 설정 기준으로 산출하며 시계 화면 라벨(`체감`/`기온`) 연동
- [x] **웹 설정 UI 추가** (`web/index.html`): `달리기 날씨 설정` 카드 신설 — 러너 성향 프리셋 4종(`표준 (권장)` · `추위 민감` · `열이 많음` · `사계절`), 온도 판별 기준 토글(`체감온도`/`실제 기온`), 실시간 온도 구간 바, 추위/최적/더위/바람 슬라이더 및 현재 달리기 지수 배지 제공
- [x] **빌드·테스트 검증**:
  - `uvx --from platformio pio run`: `firmware.bin` = `514,512 B` (한도 `516,096 B`, 여유 `1,584 B`), RAM `44,240 B` (54.0%)
  - `python3 tests/run_safety_tests.py`: PASS
  - `node --check` (웹 JS 문법) & 스코어링 10종 시나리오 검증 PASS
  - 실기기(`http://172.30.1.82/`) `V1.3.2-kr.7` OTA 배포 및 검증 완료 (`recovery: false`, `heap: 24,872 B`, `heapLow: 23,968 B`, `야탑1동` `runScore: 72 (좋음)`, `/config` `runfeels/runmin/runoptmin/runoptmax/runmax/runwind` 노출 확인)
  - `README.md` 달리기 날씨 및 설정 가이드 반영, 스크린샷 5종([kr_faces.png](images/kr_faces.png), [kr_running_faces.png](images/kr_running_faces.png), [kr_settings-overview.png](images/kr_settings-overview.png), [kr_settings-weather.png](images/kr_settings-weather.png), [kr_settings-running.png](images/kr_settings-running.png)) 갱신 완료

---

## v1.3.2-kr.8 개선 작업 (2026-12-09)

### 1. NTP 자동 폴백 순환 및 `시간 동기화 중` 무한 대기 방지
- [x] **원인**: `LWIP2_LOW_MEMORY_LOW_FLASH`(`LWIP_FEATURES=0`) 빌드에서 `SNTP_MAX_SERVERS=1`로 제한되어 단일 `cfg.ntp`만 조회되며, 설정된 NTP 서버(예: IP 변경 전 `172.30.1.1`)가 응답하지 않으면 `timeValid`가 영구히 `false`로 남아 `"시간 동기화 중"` 화면에서 넘어가지 못하는 문제 확인
- [x] **NTP 폴백 순환 (`src/main.cpp`)**: `serviceNtp()` 상태 머신 추가 — 설정된 `cfg.ntp`를 10초 시도한 뒤 응답이 없으면 `pool.ntp.org`, `time.google.com` 순으로 자동 전환(10초 간격). 공백 입력·빈 값은 `pool.ntp.org`로 보정하며 사용자의 저장된 `cfg.ntp`는 보존
- [x] **동기화 화면 통과(`ntpGiveUp`) 및 백그라운드 복구**: 모든 후보 서버가 1회 실패하면 `ntpGiveUp = true`로 전환하여 `faceDraw(..., timeValid || ntpGiveUp)`로 시계/날씨 페이스를 정상 표시하고, 이후 60초 간격으로 백그라운드 재시도를 유지하여 동기화 성공 시 즉시 실 시각으로 갱신(`isNight` 야간 밝기 및 `/status["time"]`은 `timeValid` 기준 유지)
- [x] **웹 UI 안내 (`src/main.cpp`, `web/index.html`)**: `/status`에 `ntpFallback` 필드 노출, 상태 타일 및 NTP 설정 입력란 하단에 대체 서버 시도·사용 상태 표시
- [x] **빌드·테스트 검증**:
  - `uvx --from platformio pio run`: `firmware.bin` = `515,248 B` (한도 `516,096 B`, 여유 `848 B`), RAM `44,284 B` (54.1%)
  - `python3 tests/run_safety_tests.py`: PASS
  - `uv run --with pillow python3 tests/face_preview/run_face_preview.py`: PASS (`0`픽셀 차이)
