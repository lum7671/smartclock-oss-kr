# SmartClock-OSS 한국어 버전 (smartclock-oss-kr)

[SmartClock-OSS](https://github.com/michaeldale/smartclock-oss) `v1.3.2` 기반의 **한국어 지원 및 한국 기상청(KMA) 연동** 펌웨어(`1.3.2-kr.1`)입니다. ESP8266(SD Pro) 실기기 OTA 업데이트 및 라이브 동작 검증을 완료했습니다.

![한국어 시계 화면 8종](docs/images/kr_faces.png)

## 한국어 버전 주요 변경 사항

- **시계 화면 한글 11,172자 지원**: 16×16·24×24 이중 조합형 비트맵 폰트를 bounding-box 압축(**7,520 B `PROGMEM`**)으로 내장해, 단일 `.bin` OTA를 유지하면서 모든 기본 페이스·안내 화면·커스텀 페이스에서 한글(`가`~`힣`)을 출력합니다.
  - **폰트 출처 및 사용 허가**: 본 프로젝트에 포함된 한글 비트맵 폰트([`fonts/`](fonts/))는 **세벌식 편집기 폰트**를 출처로 하며, 원 저자의 승인을 받아 본 오픈소스 프로젝트에 사용하고 있습니다.
- **한국 기상청(KMA) 날씨 연동**:
  - **API 키 불필요**: 기상청 동네예보 RSS(`queryDFS.jsp`)를 기본으로 사용해 현재 날씨와 오늘/내일/모레 **3일 예보**를 15분마다 자동 갱신합니다.
  - **초단기실황 보강 (선택)**: 공공데이터포털 API 키 입력 시 `getUltraSrtNcst`로 매시 정각 실황 관측값(기온·습도·풍속·강수형태)을 보강합니다.
  - **한국 도시 & 격자 변환**: 한국 주요 40개 도시 좌표·격자(`PROGMEM`) 내장, `위도,경도` 직접 입력, LCC 격자 변환, 체감온도 및 태양 일출/일몰 계산(`nightAuto` 호환)을 지원하며, 필요 시 웹 UI에서 **Open-Meteo**(전 세계 4일 예보)로 전환할 수 있습니다.
- **서울 시간대(`KST-9`) 및 한국어 웹 설정 페이지**: `KST-9`를 기본 시간대로 적용하고 시간대 목록 최상단에 서울 옵션을 추가했으며, 웹 설정 UI 전체를 한국어로 제공합니다.
- **OTA 플래시 예산 최적화**: 4m3m OTA 상한(`516,096 B`) 내 여유 공간 확보를 위해 `ESP8266mDNS`(`.local`)를 제거했습니다(`firmware.bin` `505,728 B`, 여유 `10,368 B`). 접속은 부팅 화면 IP 또는 공유기 DHCP 호스트명(`smartclock-XXXXXX`)을 이용하세요.

## 한국어 웹 설정 페이지

![한국어 설정 페이지: 상태 개요, 화면 설정, 야간 모드](docs/images/kr_settings-overview.png)

![시간 및 지역(서울 KST-9) 및 날씨 설정(기상청)](docs/images/kr_settings-weather.png)

| 모바일 화면 | 시스템 정보 및 펌웨어 업데이트 |
|---|---|
| ![모바일 화면](docs/images/kr_settings-phone.png) | ![시스템 정보 및 펌웨어 업데이트](docs/images/kr_settings-system.png) |

![외부 연동: 커스텀 페이스, Home Assistant 대시보드, MQTT](docs/images/kr_settings-integrations.png)

## 한국어 버전 개발 문서

- [docs/KOREAN_VERSION_PLAN.md](docs/KOREAN_VERSION_PLAN.md): 사전 타당성 검토(한글 폰트·기상청 API·서울 시간대) 및 아키텍처 개발 계획서
- [docs/KOREAN_VERSION_PROGRESS.md](docs/KOREAN_VERSION_PROGRESS.md): 단계별 진행 체크리스트, 플래시/RAM 사용량 추적, 실기기 검증 및 트러블슈팅 로그

---

# SmartClock-OSS

Open replacement firmware for the "Smart Weather Clock" sold as **SD Pro**: a small
ESP8266 desk clock with a 240×240 IPS screen, and a GeekMagic-style clone. It is written
from scratch from a reverse-engineering of the stock firmware; no vendor code is reused.
You install it from the clock's own update page. No cables, soldering or opening the case
are needed.

![The seven clock faces](docs/images/faces.png)

## Features

- **Seven clock faces:** Classic, Dial, Weather, Forecast, Flip (with a fold
  animation), Simple, and Photo. Faces rotate automatically if you want them to, and
  skip any that have nothing to show yet.
- **Weather and a 4-day forecast with no API key**, from
  [Open-Meteo](https://open-meteo.com/). Type a city ("Sydney" or "Sydney, AU").
- **Correct local time all year**: time zones include daylight-saving rules.
- **Your photos**: the settings page crops and resizes them to 240×240 in your browser
  before uploading.
- **A modern settings page** for faces, colours, brightness, night dimming, time zone,
  weather, WiFi, photos and firmware updates. It works on phones and in dark mode, and
  needs no internet connection on the clock's setup network.
- **Password protected:** one password, shown on the clock, protects the settings page
  and the setup network.
- **Hard to brick:** firmware updates are checked before anything is written, the setup
  network is always on, and there is a recovery mode reached by power cycling. See
  [Recovery](#recovery).
- **Integrations (optional, off by default):** design your own faces as JSON with live
  values, show Home Assistant dashboards via
  [geekmagic-hacs](https://github.com/adrienbrault/geekmagic-hacs), and connect to
  Home Assistant over MQTT. See [docs/specifications/integrations-api.md](docs/specifications/integrations-api.md).
- **Private:** no cloud account, no tracking, and WiFi passwords are never exposed by the
  web API (the stock firmware returned them in plain text).

## Settings page

Everything is set from a web page on the clock: faces, colours, night mode, time zone,
weather, WiFi, photos, integrations and firmware updates. It works on a phone, follows
your light or dark mode, and needs no internet connection on the setup network.

![Settings page: overview, faces and night mode](docs/images/settings-overview.png)

| On a phone | System: password, backup and reset |
|---|---|
| ![Settings page on a phone, dark mode](docs/images/settings-phone.png) | ![System card](docs/images/settings-system.png) |

![Integrations: custom faces, Home Assistant dashboards and MQTT](docs/images/settings-integrations.png)

## Supported devices

| Device | Status |
|---|---|
| "Smart Weather Clock" **SD Pro**, stock firmware V1.0.6 | Tested: installed from the stock update page and updated since |
| SD Pro, stock firmware V1.0.4 | Same flash layout as V1.0.6 (checked from the image); not tested on a device |
| GeekMagic SmallTV, SmallTV Ultra and other models | **Not supported.** Different boards and pin-outs |

Your clock's update page should say *"Please use the firmware of SD PRO"*. If it does not,
this firmware is not for your clock.

## Install

> **Read first.** Going back to the original firmware is not possible over WiFi. It needs a
> USB-serial adapter wired to the board. Keep the clock powered during the update. If
> something goes wrong after installing, see [Recovery](#recovery).

1. Download **`SDPro_SmartClockOSS_v<version>.bin`** from the
   [latest release](../../releases/latest). Keep the file name: the stock update page only
   accepts files whose names start with `SDP`.
2. Open the clock's web page in a browser (its IP address is shown on the clock when it
   starts), and find **Firmware Update (OTA)**.
3. Choose the downloaded file and press **Start Update**. Confirm, then wait for
   "Update Success". The clock restarts by itself within about 30 seconds.
4. On your phone or computer, join the WiFi network **Smart Weather Clock** with the
   password shown on the clock, and open **http://192.168.4.1/**. Sign in with the same
   password.
5. In the **WiFi** card, pick your network, enter its password, and press
   **Connect & restart**.
6. The clock shows its new address when it connects. Open that address in a browser to
   choose faces, set your city and time zone, and add photos.

The clock also announces itself as `smartclock-XXXXXX` (unique per clock) for mDNS
(`http://smartclock-XXXXXX.local/` from the same network) and in your router's list of
devices.

Later updates are installed from the **Firmware update** card on our settings page. It
accepts only SmartClock-OSS images and checks each one before writing.

## Recovery

- The **Smart Weather Clock** setup network stays on at all times, so you can always
  reach **http://192.168.4.1/**, even when your home WiFi is down or wrong.
- **Forgotten the password?** On the sign-in page, press **Show the password on the
  clock**, or use recovery mode below, which shows it on screen.
- **Recovery mode:** power the clock on for less than 10 seconds, twice, then power it on
  and leave it. The screen shows "Recovery". In recovery the setup network is open and
  no sign-in is needed. You can install firmware, and **Restart** returns to normal. The clock also enters recovery by itself if it crashes
  during startup.
- Settings and photos live in the clock's own storage and survive firmware updates.

More detail: [docs/MIGRATION.md](docs/MIGRATION.md).

## Known limitations

- The web page uses plain HTTP: someone already on your network can watch the traffic.
  The password stops them changing anything without it.
- Recovery mode (power cycling, or a crash during startup) is deliberately open.
- Animated GIFs are not played; the Photo face shows JPEGs.
- There is no way back to the stock firmware without a USB-serial adapter.

## Building from source

Requires [PlatformIO](https://platformio.org/).

```bash
pio run
```

The image is `.pio/build/esp12e/firmware.bin`. The build fails if the image would be too
large to update over the air (about 504 KB). Offline tests:

```bash
python tests/run_safety_tests.py
```

```bash
python tests/face_preview/run_face_preview.py
```

The first checks the update validation, recovery logic and flash layout. The second
renders every clock face to PNG on your computer and checks the screen-update logic.

For your own builds you can compile in fallback WiFi details: copy `secrets.example.ini`
to `secrets.ini` (git-ignored). Release images are built with
`python scripts/make_release.py`, which ignores `secrets.ini` and refuses to finish if the
image contains its values.

## Project documents

- [CHANGELOG.md](CHANGELOG.md): release history.
- [docs/STATUS.md](docs/STATUS.md): what has been shown on hardware.
- [docs/specifications/hardware.md](docs/specifications/hardware.md): hardware and pin map.
- [docs/specifications/stock-firmware-analysis.md](docs/specifications/stock-firmware-analysis.md):
  stock firmware analysis.
- [docs/decisions](docs/decisions/README.md), [docs/issues](docs/issues/README.md) and
  [docs/plans](docs/plans/README.md): design records, known issues and plans.

## Licence

SmartClock-OSS is free software under the [GNU General Public License v3.0](LICENSE).
Firmware images also contain third-party components under their own licences: the
ESP8266 Arduino core (LGPL-2.1), TFT_eSPI (FreeBSD/MIT), ArduinoJson (MIT) and ChaN's
TJpgDec (BSD-style). Weather data is provided by [Open-Meteo](https://open-meteo.com/)
under CC BY 4.0.

This project is not affiliated with GeekMagic or the makers of the SD Pro clock.

## Repository layout

```
platformio.ini        build and panel configuration
scripts/              build options (size guard, secrets) and the release script
include/pins.h        pin map
src/main.cpp          boot, recovery, WiFi, web API, updates
src/faces.cpp         the seven clock faces
src/weather.cpp       Open-Meteo geocoding, weather and forecast
src/config.h          settings stored on the clock (/config.json)
web/index.html        settings page (compressed into the firmware at build time)
tests/                offline safety tests and the face preview
docs/                 status, migration, specifications, decisions, issues, plans
```
