# SmartClock-OSS 한국어 버전 (smartclock-oss-kr) 개발 계획서

작성일: 2026-12-04  
기준 버전: SmartClock-OSS v1.3.2 (`b214f30`)  
대상 하드웨어: ESP8266 (ESP-12, 4MB Flash, `eagle.flash.4m3m.ld`) + ST7789 240×240 IPS SPI

---

## 1. 사전 타당성 검토 결과 (3대 핵심 질문)

### Q1. 한글 표현이 가능할까? → **가능 (100% 구현)**
- **제약 조건**: OTA 단일 바이너리 한계(`MAX_IMAGE = 0x7E000`, 516,096 B). 베이스라인(`v1.3.2`) 이미지 크기가 `504,496 B`로 잔여 여유가 **11,600 B**에 불과해 완성형 11,172자 비트맵(약 350 KB)이나 대형 TTF/VLW 폰트는 플래시에 들어갈 수 없음.
- **해결책 (8×4×4 조합형 비트맵 폰트 + Tight BBox 압축)**:
  - MIT/OFL 오픈소스 [`iolo/8x4x4-fonts`](https://github.com/iolo/8x4x4-fonts)의 `han_sans.fnt`(16×16 고딕, 11,520 B)를 사용.
  - 빈 filler 16개 제거 후 344개 자모(초성 8벌×19 + 중성 4벌×21 + 종성 4벌×27)에 대해 **2바이트 bounding-box 패킹**을 적용하면 **`PROGMEM` 4,342 바이트(4.24 KB)**만으로 **현대 한글 11,172자 전체(`가`~`힣`)**를 렌더링 가능.
  - 기존 `TFT_eSPI` 숫자/영문 RLE 폰트(Font 2, 4, 6, 8)와 혼용하며, ASCII 전용 문자열은 기존 `TFT_eSPI::drawString()` 경로를 그대로 타므로 기존 시계 숫자 품질·속도가 100% 유지됨.
  - 단일 `.bin` OTA 업데이트 호환(LittleFS 추가 폰트 파일 불필요) 및 커스텀 페이스/도시명/날씨/안내 화면 모두 한글 지원.
- **웹 설정 페이지 (`web/index.html`)**: UTF-8 HTML을 gzip 레벨 9로 압축하여 `PROGMEM`에 내장 (+약 1.5~2.5 KB).

### Q2. 한국 기상청(KMA) 정보로 기상정보를 보여줄 수 있을까? → **가능 (100% 구현)**
- **라이브 엔드포인트 검증 결과**:
  - Open-Meteo `models=kma_seamless`: 2026-03-31 구형 UM/LDPS/GDPS 모델 종료로 현재 `null` 반환 (사용 불가).
  - Open-Meteo 지오코딩: `"서울"`, `"분당"`, `"제주"` 검색 결과 없음(빈 응답), `"부산"`은 충주시 동량면 산(`부산`)으로 오매칭됨.
  - **기상청 동네예보 RSS** (`http://www.kma.go.kr/wid/queryDFS.jsp?gridx=NX&gridy=NY`): **API 키 불필요**, Plain HTTP(ESP8266에서 TLS 오버헤드 없이 동작), 응답 크기 ~6.3 KB XML, 3시간 간격 **오늘/내일/모레 3일 예보** 실시간 정상 응답 확인.
  - **공공데이터포털 단기예보 API** (`http://apis.data.go.kr/1360000/VilageFcstInfoService_2.0/getUltraSrtNcst`): Plain HTTP 지원 확인. 인증키(`SERVICE_KEY`)가 필요하므로 **선택적 보강 옵션(`cfg.kmaKey`)**으로 지원하여, 키 입력 시 매시 정각 초단기실황 관측값으로 현재 기온/습도/풍속/강수형태를 정밀 보강.
- **부가 구현 요소**:
  - 위도/경도 → 기상청 격자 `(nx, ny)` Lambert Conformal Conic 변환 함수 내장.
  - 한국 주요 ~39개 도시 `PROGMEM` 좌표/격자 테이블(한글·영문명 모두 매칭) + 위·경도 직접 입력(`37.5665, 126.9780`) 지원.
  - 체감온도 계산식 및 태양 일출/일몰 천문 계산(`nightAuto` 일몰~일출 야간 밝기 자동 조절 호환).
  - 사용자가 원할 경우 해외 체류·4일 예보용으로 Open-Meteo(`openmeteo`) 전환 옵션도 유지.

### Q3. Time Zone에 Seoul 선택을 추가할 수 있을까? → **가능 (100% 구현)**
- 한국 표준시 POSIX TZ 규칙 `KST-9` (UTC+9, 서머타임 없음, `timezoneMin = 540`)를 펌웨어 기본값으로 적용.
- `web/index.html` 시간대 `<select id="tz">` 최상단에 `서울 (한국 표준시 · KST)` 옵션 추가.

---

## 2. 플래시 및 메모리 예산 목표

| 항목 | 베이스라인 (`v1.3.2`) | 목표 변화량 | 비고 |
|---|---:|---:|---|
| `firmware.bin` | 504,496 B (98%) | ≤ 516,096 B (`0x7E000`) | **가용 여유 11,600 B** |
| `web/index.html.gz` | 16,463 B | +1,500 ~ 2,500 B | 한국어 UI + KMA 설정 |
| `kr_font_data.h` | 0 B | +4,342 B | 344 자모 + 오프셋 테이블 |
| `kr_font.cpp` + `weather.cpp` | — | +3,500 ~ 4,500 B | UTF-8/조합기, KMA RSS/실황, 격자/태양 |
| 정적 RAM | 43,060 B (52.6%) | +0 ~ 512 B | 문자열 테이블 `PROGMEM` 배치 |

> **예산 초과 시 레버**: 만약 516,096 B(`0x7E000`)를 초과할 경우 HTML 공백 최소화/불필요 문구 축소 또는 `mDNS`(약 19.9 KB) 조정 여부를 검토(재계획 기준).

---

## 3. 단계별 개발 계획 (Step 1 ~ Step 7)

- **Step 1: 베이스라인 확인 및 계획서·진행문서 작성**
  - 베이스라인 빌드 크기 확인(`504,496 B`), `docs/KOREAN_VERSION_PLAN.md` 및 `docs/KOREAN_VERSION_PROGRESS.md` 생성.
- **Step 2: 8×4×4 조합형 한글 폰트 생성기 및 렌더링 엔진 구현**
  - `scripts/gen_kr_font.py` → `src/kr_font_data.h` 생성.
  - `src/kr_font.h`, `src/kr_font.cpp` 구현 (`utf8Next`, `krCompose`, `uiTextWidth`, `uiDrawText`).
  - `tests/face_preview` 호스트 목업에 `pgm_read_word` 및 `kr_font.cpp` 빌드 연결.
- **Step 3: 서울 시간대(`KST-9`) 및 한국어 기본 설정·부팅 화면 적용**
  - `src/config.h`: 기본 도시 `"서울"`, `tz = "KST-9"`, `timezoneMin = 540`, `wxProvider = "kma"`, `kmaKey` 추가.
  - `src/main.cpp`: `FW_VERSION = "1.3.2-kr.1"`, `centerText()` 한글 폰트 연동, 설정 API(`wxprovider`, `kmakey`, `kmakeyset` 마스킹), 부팅/설정/복구 화면 한국어화.
- **Step 4: 한국 기상청(KMA) 날씨 연동 (`src/weather.cpp`)**
  - 한국 주요 도시 테이블, LCC 격자 변환, 일출/일몰·체감온도 계산, KMA RSS XML 스트리밍 파서, 선택적 초단기실황 API(`getUltraSrtNcst`), Open-Meteo 한국어 문구 적용.
  - 안전 테스트 규칙(`%f`, `scanf`, `toFloat` 금지) 준수.
- **Step 5: 시계 화면 7종 한국어화 및 프리뷰 시각 검증 (`src/faces.cpp`)**
  - 요일/날짜/오전·오후/라벨/안내 문구 한국어화, UTF-8 안전 문자열 트림, KMA 3일 예보 카드 레이아웃(3칸 넓게) 및 Open-Meteo 4일 예보(4칸) 동시 지원.
  - `tests/face_preview/preview.cpp` 한글·3일 예보 테스트 케이스 추가 및 `sheet.png` 시각 검수, incremental redraw 0-pixel diff 확인.
- **Step 6: 웹 설정 페이지 한국어화 및 서울 시간대·기상청 UI (`web/index.html`)**
  - `<html lang="ko">`, 시간대 드롭다운 최상단 서울(`KST-9`), 날씨 제공자 선택(`기상청` / `Open-Meteo`), 한국 도시 빠른 선택, 선택적 `kmakey` 입력 UI, 전체 카드·모달·토스트 한국어 번역.
- **Step 7: 최종 검증, 문서 마무리 및 기억/토큰 정리**
  - `pio run` 크기 검증, `tests/run_safety_tests.py` PASS, `tests/face_preview/run_face_preview.py` PASS.
  - `docs/KOREAN_VERSION_PROGRESS.md` 완료 처리, `engrim_add`, `rtk gain` 확인.

---

## 4. 사용자 선택 사항 (필요 시)
- **기상청 API 키 없이 바로 사용 가능**: 기본 제공되는 기상청 동네예보 RSS(`queryDFS.jsp`)는 인증키 없이 즉시 동작합니다.
- **선택적 초단기실황 정밀 관측**: 공공데이터포털([data.go.kr](https://www.data.go.kr))에서 "기상청_단기예보 ((구)_동네예보) 조회서비스" 활용 신청 후 발급받은 일반 인증키(Decoding/Encoding 키)를 웹 설정 페이지의 **기상청 API 키(선택)** 란에 입력하면 매시 정각 실황 관측값으로 현재 기온·습도·풍속이 보강됩니다.
