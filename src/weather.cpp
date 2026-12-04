#include "weather.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h"

Weather wx;
Forecast fc;

static String urlEncode(const String& s) {
  static const char hex[] = "0123456789ABCDEF";
  String out;
  for (unsigned i = 0; i < s.length(); ++i) {
    char c = s[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') out += c;
    else { out += '%'; out += hex[(c >> 4) & 15]; out += hex[c & 15]; }
  }
  return out;
}

// Parse a decimal float using integer arithmetic (float parsing libc functions are dropped from link).
static float parseDec(const char* s) {
  while (*s == ' ' || *s == '\t') ++s;
  bool neg = (*s == '-');
  if (neg || *s == '+') ++s;
  long ip = 0, fp = 0, div = 1;
  while (*s >= '0' && *s <= '9') ip = ip * 10 + (*s++ - '0');
  if (*s == '.') {
    ++s;
    for (int i = 0; i < 4 && *s >= '0' && *s <= '9'; ++i) {
      fp = fp * 10 + (*s++ - '0');
      div *= 10;
    }
  }
  float v = (float)ip + (float)fp / (float)div;
  return neg ? -v : v;
}

static bool httpGet(WiFiClient& client, HTTPClient& http, const String& url) {
  if (WiFi.status() != WL_CONNECTED) { wx.error = F("WiFi 미연결"); return false; }
  http.useHTTP10(true);
  http.setTimeout(10000);
  if (!http.begin(client, url)) { wx.error = F("잘못된 요청"); return false; }
  int code = http.GET();
  if (code != 200) {
    http.end();
    if (code == 404) wx.error = F("도시를 찾을 수 없음");
    else if (code < 0) wx.error = String(F("날씨 서버 연결 실패 (")) + code + ")";
    else wx.error = String(F("날씨 서버 오류 ")) + code;
    return false;
  }
  return true;
}

static bool httpJson(const String& url, JsonDocument& doc, JsonDocument* filter = nullptr) {
  WiFiClient client; HTTPClient http;
  if (!httpGet(client, http, url)) return false;
  DeserializationError e = filter ? deserializeJson(doc, http.getStream(), DeserializationOption::Filter(*filter))
                                  : deserializeJson(doc, http.getStream());
  http.end();
  if (e) { wx.error = F("날씨 데이터 오류"); return false; }
  return true;
}

// ---- WMO / KMA icon & Korean text helpers ------------------------------------
static const char* wmoIcon(int code) {
  if (code == 0) return "01";
  if (code == 1) return "02";
  if (code == 2) return "03";
  if (code == 45 || code == 48) return "50";
  if ((code >= 51 && code <= 57) || (code >= 80 && code <= 82)) return "09";
  if (code >= 61 && code <= 65) return "10";
  if (code == 66 || code == 67 || (code >= 71 && code <= 77) || code == 85 || code == 86) return "13";
  if (code >= 95) return "11";
  return "04";
}

static void wmoText(int code, String& main, String& desc) {
  switch (code) {
    case 0:  main = F("맑음"); desc = F("맑음"); break;
    case 1:  main = F("맑음"); desc = F("대체로 맑음"); break;
    case 2:  main = F("구름"); desc = F("구름 조금"); break;
    case 45: case 48: main = F("안개"); desc = F("안개"); break;
    case 51: case 53: case 55: case 56: case 57: main = F("이슬비"); desc = F("이슬비"); break;
    case 61: main = F("비"); desc = F("약한 비"); break;
    case 63: main = F("비"); desc = F("비"); break;
    case 65: main = F("비"); desc = F("강한 비"); break;
    case 66: case 67: main = F("눈비"); desc = F("진눈깨비"); break;
    case 71: case 73: case 75: case 77: case 85: case 86: main = F("눈"); desc = F("눈"); break;
    case 80: case 81: case 82: main = F("소나기"); desc = F("소나기"); break;
    case 95: case 96: case 99: main = F("뇌우"); desc = F("천둥번개"); break;
    default: main = F("흐림"); desc = F("흐림"); break;
  }
}

static void kmaSkyPty(int sky, int pty, bool day, String& icon, String& main, String& desc) {
  const char* ic = "04";
  switch (pty) {
    case 1: ic = "10"; main = F("비"); desc = F("비"); break;
    case 2: case 6: ic = "13"; main = F("비/눈"); desc = F("비 또는 눈"); break;
    case 3: case 7: ic = "13"; main = F("눈"); desc = F("눈"); break;
    case 4: ic = "09"; main = F("소나기"); desc = F("소나기"); break;
    case 5: ic = "09"; main = F("빗방울"); desc = F("빗방울"); break;
    default:
      if (sky == 1)      { ic = "01"; main = F("맑음"); desc = F("맑음"); }
      else if (sky == 3) { ic = "03"; main = F("구름많음"); desc = F("구름 많음"); }
      else               { ic = "04"; main = F("흐림"); desc = F("흐림"); }
      break;
  }
  icon = String(ic) + (day ? "d" : "n");
}

static int weekdayOf(const char* d) {   // "2026-10-05" -> 0 = Sunday (Sakamoto)
  if (strlen(d) < 10) return 0;
  int y = atoi(d), m = atoi(d + 5), day = atoi(d + 8);
  static const uint8_t t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 1 || m > 12) return 0;
  if (m < 3) y -= 1;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + day) % 7;
}

static String coord(float v) {
  long q = lroundf(v * 1e4f);
  String out = q < 0 ? "-" : "";
  q = labs(q);
  char frac[6]; snprintf(frac, sizeof(frac), "%04ld", q % 10000);
  return out + String(q / 10000) + "." + frac;
}

// ---- Built-in Korean city table (PROGMEM) & KMA LCC grid ---------------------
// Format: "한글|English|lat*100|lon*100|nx|ny|dongCode\n"
static const char KR_CITIES[] PROGMEM =
    "서울|Seoul|3757|12698|60|127|1111060000\n"
    "부산|Busan|3518|12908|97|74|2611057000\n"
    "대구|Daegu|3587|12860|89|90|2711064000\n"
    "인천|Incheon|3746|12671|55|124|2820053000\n"
    "광주|Gwangju|3516|12685|59|74|1224073000\n"
    "대전|Daejeon|3635|12738|67|99|3017059000\n"
    "울산|Ulsan|3554|12931|102|84|3114056000\n"
    "세종|Sejong|3648|12729|65|104|3611055000\n"
    "수원|Suwon|3726|12703|61|120|4111369000\n"
    "성남|Seongnam|3742|12713|63|124|4113151000\n"
    "분당|Bundang|3738|12712|62|123|4113552000\n"
    "고양|Goyang|3766|12683|59|130|4128159000\n"
    "용인|Yongin|3724|12718|64|119|4146151000\n"
    "화성|Hwaseong|3720|12683|62|119|4159751000\n"
    "평택|Pyeongtaek|3699|12711|61|115|4122066000\n"
    "안양|Anyang|3739|12696|59|123|4117158200\n"
    "부천|Bucheon|3750|12677|57|125|4119457000\n"
    "의정부|Uijeongbu|3774|12703|61|131|4115059500\n"
    "파주|Paju|3776|12678|56|131|4148051000\n"
    "춘천|Chuncheon|3788|12773|72|133|5111067500\n"
    "원주|Wonju|3734|12792|77|122|5113053000\n"
    "강릉|Gangneung|3775|12888|93|131|5115061500\n"
    "청주|Cheongju|3664|12749|69|107|4311152500\n"
    "충주|Chungju|3699|12793|77|114|4313053500\n"
    "천안|Cheonan|3681|12711|63|110|4413151000\n"
    "아산|Asan|3679|12700|60|110|4420057000\n"
    "전주|Jeonju|3582|12715|63|89|5211160500\n"
    "군산|Gunsan|3597|12674|56|92|5213068000\n"
    "목포|Mokpo|3481|12639|50|66|1211051000\n"
    "여수|Yeosu|3476|12766|74|66|1213062500\n"
    "순천|Suncheon|3495|12749|70|70|1215056000\n"
    "포항|Pohang|3602|12937|102|94|4711152500\n"
    "경주|Gyeongju|3586|12922|100|90|4713055000\n"
    "구미|Gumi|3612|12834|84|96|4719051000\n"
    "안동|Andong|3657|12873|91|105|4717069000\n"
    "창원|Changwon|3523|12868|91|77|4812352000\n"
    "진주|Jinju|3518|12811|81|75|4817074000\n"
    "김해|Gimhae|3523|12889|94|77|4825054000\n"
    "제주|Jeju|3350|12653|53|38|5011059000\n"
    "서귀포|Seogwipo|3325|12656|53|32|5013053000\n";

static String cleanKrName(String s) {
  s.trim();
  int comma = s.indexOf(',');
  if (comma > 0) s = s.substring(0, comma);
  s.trim();
  const char* suffix[] = {"특별시", "광역시", "특별자치시", "특별자치도", "시"};
  for (const char* suf : suffix) {
    if (s.endsWith(suf) && s.length() > strlen(suf)) {
      s = s.substring(0, s.length() - strlen(suf));
      break;
    }
  }
  s.trim();
  return s;
}

static bool lookupKrCity(const String& raw, float& lat, float& lon, int& nx, int& ny, String& label, String& dongCode) {
  String q = cleanKrName(raw);
  if (q.isEmpty()) return false;
  String ql = q; ql.toLowerCase();
  const char* p = KR_CITIES;
  char line[80];
  while (pgm_read_byte(p)) {
    size_t i = 0;
    char ch;
    while ((ch = (char)pgm_read_byte(p++)) != '\0' && ch != '\n' && i < sizeof(line) - 1) line[i++] = ch;
    line[i] = 0;
    char* f[7]; int nf = 0;
    char* tok = line;
    f[nf++] = tok;
    while (*tok && nf < 7) {
      if (*tok == '|') { *tok = 0; f[nf++] = tok + 1; }
      ++tok;
    }
    if (nf < 7) continue;
    String en = f[1]; en.toLowerCase();
    if (q == f[0] || ql == en) {
      lat = atoi(f[2]) / 100.0f;
      lon = atoi(f[3]) / 100.0f;
      nx = atoi(f[4]);
      ny = atoi(f[5]);
      label = f[0];
      dongCode = f[6];
      return true;
    }
  }
  return false;
}

// Parse "37.5665, 126.9780" direct coordinate input.
static bool parseLatLon(const String& raw, float& lat, float& lon) {
  int comma = raw.indexOf(',');
  if (comma <= 0) return false;
  String a = raw.substring(0, comma), b = raw.substring(comma + 1);
  a.trim(); b.trim();
  if (a.isEmpty() || b.isEmpty()) return false;
  auto isNum = [](const String& s) {
    bool dot = false;
    for (unsigned i = 0; i < s.length(); ++i) {
      char c = s[i];
      if (i == 0 && (c == '-' || c == '+')) continue;
      if (c == '.' && !dot) { dot = true; continue; }
      if (!isdigit((unsigned char)c)) return false;
    }
    return true;
  };
  if (!isNum(a) || !isNum(b)) return false;
  float la = parseDec(a.c_str()), lo = parseDec(b.c_str());
  if (la < -90.0f || la > 90.0f || lo < -180.0f || lo > 180.0f) return false;
  lat = la; lon = lo;
  return true;
}

static bool latLonToKmaGrid(float lat, float lon, int& nx, int& ny) {
  if (lat < 31.0f || lat > 41.0f || lon < 123.0f || lon > 133.0f) return false;
  const float DEGRAD = 3.14159265f / 180.0f;
  const float SN = 0.71556685f, RO = 1366.777783f;
  // 4th-degree polynomial for ra(lat) over Korea (0 grid mismatch vs powf/tanf).
  float d = lat - 36.0f;
  float ra = (((1e-7f * d - 0.0010083f) * d + 0.0300063f) * d - 21.7696772f) * d + 1410.2051956f;
  float theta = (lon - 126.0f) * DEGRAD * SN;
  nx = (int)floorf(ra * sinf(theta) + 43.0f + 0.5f);
  ny = (int)floorf(RO - ra * cosf(theta) + 136.0f + 0.5f);
  return nx >= 1 && nx <= 149 && ny >= 1 && ny <= 253;
}

static bool geocodeOpenMeteo() {
  String name = cfg.city, cc;
  name.trim();
  int comma = name.lastIndexOf(',');
  if (comma > 0) { cc = name.substring(comma + 1); cc.trim(); cc.toUpperCase(); name = name.substring(0, comma); name.trim(); }
  if (name.length() < 2) { wx.error = F("도시를 입력하세요"); return false; }
  String url = "http://geocoding-api.open-meteo.com/v1/search?count=1&language=ko&format=json&name=" + urlEncode(name);
  if (cc.length() == 2) url += "&countryCode=" + cc;
  JsonDocument filter;
  JsonObject r = filter["results"].add<JsonObject>();
  r["name"] = true; r["latitude"] = true; r["longitude"] = true; r["country_code"] = true; r["admin1"] = true;
  JsonDocument doc;
  if (!httpJson(url, doc, &filter)) return false;
  JsonObject hit = doc["results"][0];
  if (hit.isNull()) { wx.error = F("도시를 찾을 수 없음"); return false; }
  cfg.lat = hit["latitude"] | NAN;
  cfg.lon = hit["longitude"] | NAN;
  String label = (const char*)(hit["name"] | "");
  const char* region = hit["admin1"] | "";
  if (*region && label != region) label += String(", ") + region;
  const char* country = hit["country_code"] | "";
  if (*country) label += String(", ") + country;
  cfg.geoName = label;
  cfg.geoFor = cfg.city;
  cfg.save();
  return !isnan(cfg.lat) && !isnan(cfg.lon);
}

static bool lookupKmaDongByCoord(float lat, float lon, int& nx, int& ny, String& dongCode, String& label) {
  if (!latLonToKmaGrid(lat, lon, nx, ny)) return false;
  String url = String(F("http://www.weather.go.kr/w/rest/zone/find/dong.do?x=")) + nx +
               F("&y=") + ny + F("&lat=") + coord(lat) + F("&lon=") + coord(lon) + F("&lang=kor");
  JsonDocument filter;
  JsonObject r = filter.add<JsonObject>();
  r["code"] = true; r["shortName"] = true; r["name"] = true; r["x"] = true; r["y"] = true;
  JsonDocument doc;
  if (!httpJson(url, doc, &filter)) return false;
  JsonObject hit = doc[0];
  if (hit.isNull()) return false;
  const char* code = hit["code"] | "";
  if (strlen(code) != 10) return false;
  dongCode = code;
  const char* sn = hit["shortName"] | "";
  const char* nm = hit["name"] | "";
  label = *sn ? String(sn) : String(nm);
  int gx = atoi(hit["x"] | "0"), gy = atoi(hit["y"] | "0");
  if (gx > 0 && gy > 0) { nx = gx; ny = gy; }
  return true;
}

static bool resolveCity(int& nx, int& ny, String& dongCode) {
  dongCode = "";
  if (lookupKrCity(cfg.city, cfg.lat, cfg.lon, nx, ny, cfg.geoName, dongCode)) {
    if (cfg.geoFor != cfg.city || cfg.dongCode != dongCode) {
      cfg.geoFor = cfg.city; cfg.dongCode = dongCode; cfg.save();
    }
    return true;
  }
  float la = 0, lo = 0;
  if (parseLatLon(cfg.city, la, lo)) {
    if (cfg.geoFor == cfg.city && cfg.dongCode.length() == 10 && !isnan(cfg.lat) && !isnan(cfg.lon)) {
      dongCode = cfg.dongCode;
      return latLonToKmaGrid(cfg.lat, cfg.lon, nx, ny);
    }
    cfg.lat = la; cfg.lon = lo; cfg.dongCode = "";
    String label;
    if (lookupKmaDongByCoord(la, lo, nx, ny, dongCode, label)) {
      cfg.geoName = label; cfg.dongCode = dongCode;
      cfg.geoFor = cfg.city; cfg.save();
      return true;
    }
    cfg.geoName = coord(la) + ", " + coord(lo);
    cfg.geoFor = cfg.city; cfg.save();
    return latLonToKmaGrid(cfg.lat, cfg.lon, nx, ny);
  }
  if (cfg.geoFor != cfg.city || isnan(cfg.lat) || isnan(cfg.lon)) {
    cfg.dongCode = "";
    if (!geocodeOpenMeteo()) return false;
  }
  if (cfg.dongCode.length() == 10) {
    dongCode = cfg.dongCode;
    return latLonToKmaGrid(cfg.lat, cfg.lon, nx, ny);
  }
  String label;
  if (lookupKmaDongByCoord(cfg.lat, cfg.lon, nx, ny, dongCode, label)) {
    cfg.dongCode = dongCode; cfg.save();
    return true;
  }
  return latLonToKmaGrid(cfg.lat, cfg.lon, nx, ny);
}

struct RunSlot { int8_t hour, pty, pop, reh; float temp, ws; };
static RunSlot lastRunSlots[8];
static int lastRunSlotCnt = 0;
static int8_t lastCurPty = 0;

static int runTempPenalty(float t) {
  float limLo = (float)cfg.runMinTemp;
  float optLo = (float)cfg.runOptMin;
  float optHi = (float)cfg.runOptMax;
  float limHi = (float)cfg.runMaxTemp;
  if (optLo < limLo + 2.0f) optLo = limLo + 2.0f;
  if (optHi < optLo + 2.0f) optHi = optLo + 2.0f;
  if (limHi < optHi + 2.0f) limHi = optHi + 2.0f;
  if (t >= optLo && t <= optHi) return 0;
  if (t < optLo) {
    if (t >= limLo) return (int)lroundf(62.0f * (optLo - t) / (optLo - limLo));
    return std::min(80, 62 + (int)lroundf((limLo - t) * 4.0f));
  }
  if (t <= limHi) return (int)lroundf(62.0f * (t - optHi) / (limHi - optHi));
  return std::min(80, 62 + (int)lroundf((t - limHi) * 4.0f));
}

static int calcRunScore(float tempC, int hum, float windMs, int pty, int pop, int8_t pm10G, int8_t pm25G) {
  int pen = runTempPenalty(tempC);
  if (pty == 5) pen += 35;
  else if (pty > 0) pen += 65;
  else if (pop >= 70) pen += 50;
  else if (pop >= 50) pen += 30;
  else if (pop >= 30) pen += 12;

  int8_t air = std::max(pm10G, pm25G);
  if (air == 2) pen += 12;
  else if (air == 3) pen += 65;
  else if (air >= 4) pen += 85;

  if (tempC >= (float)cfg.runOptMax) {
    if (hum >= 85) pen += 25;
    else if (hum >= 75) pen += 16;
    else if (hum >= 65) pen += 8;
  } else {
    if (hum >= 85) pen += 8;
    else if (hum >= 75) pen += 4;
    else if (hum < 25) pen += 4;
  }

  float wMax = (float)constrain((int)cfg.runWindMax, 2, 15);
  float wHalf = wMax * 0.5f, wHigh = wMax * 1.6f;
  if (windMs > wHigh) pen += std::min(65, 40 + (int)lroundf((windMs - wHigh) * 6.0f));
  else if (windMs > wMax) pen += 14 + (int)lroundf(26.0f * (windMs - wMax) / (wHigh - wMax));
  else if (windMs > wHalf) pen += (int)lroundf(14.0f * (windMs - wHalf) / (wMax - wHalf));

  int s = constrain(100 - pen, 0, 100);
  if (pty > 0 && pty != 5 && s > 35) s = 35;
  if (air == 3 && s > 35) s = 35;
  else if (air >= 4 && s > 15) s = 15;
  return s;
}

static int8_t runScoreToGrade(int score) {
  if (score >= 82) return 3;   // 최적
  if (score >= 62) return 2;   // 좋음
  if (score >= 40) return 1;   // 별로 안 좋음
  return 0;                    // 안 좋음
}

static void applyRunningScore() {
  float baseT = cfg.runUseFeels ? wx.feels : wx.temp;
  wx.runScore = (int8_t)calcRunScore(baseT, wx.humidity, wx.wind, lastCurPty, wx.popNow, wx.pm10Grade, wx.pm25Grade);
  wx.runGrade = runScoreToGrade(wx.runScore);
  int bestRank = -999;
  wx.runBestHour = -1;
  wx.runBestScore = wx.runScore;
  for (int i = 0; i < lastRunSlotCnt; ++i) {
    if (lastRunSlots[i].hour < 6 || lastRunSlots[i].hour > 24) continue;
    int sc = (i == 0) ? (int)wx.runScore
                      : calcRunScore(lastRunSlots[i].temp, lastRunSlots[i].reh, lastRunSlots[i].ws,
                                     lastRunSlots[i].pty, lastRunSlots[i].pop, wx.pm10Grade, wx.pm25Grade);
    int rank = sc - ((lastRunSlots[i].hour == 6 || lastRunSlots[i].hour == 24) ? 4 : 0);
    if (rank > bestRank) {
      bestRank = rank;
      wx.runBestHour = lastRunSlots[i].hour;
      wx.runBestScore = (int8_t)sc;
    }
  }
}

void recalcRunningIndex() {
  if (!wx.valid) return;
  applyRunningScore();
  wx.version++;
}

// Parse real-time 10-min observation, yesterday diff, and KASI sunrise/sunset.
static bool fetchKmaCurrent(const String& dongCode, bool& rainNow) {
  rainNow = false;
  if (dongCode.length() != 10) return false;
  String url = String(F("http://www.weather.go.kr/w/wnuri-fct2021/main/current-weather.do?code=")) +
               dongCode + F("&unit=m%2Fs");
  WiFiClient client; HTTPClient http;
  http.useHTTP10(true); http.setTimeout(8000);
  if (!http.begin(client, url) || http.GET() != 200) { http.end(); return false; }

  Stream& s = http.getStream();
  char buf[384];
  bool gotTemp = false, gotFeels = false;
  int airKind = 0;   // 1 = PM2.5, 2 = PM10
  uint32_t deadline = millis() + 8000;
  while ((http.connected() || s.available()) && (int32_t)(millis() - deadline) < 0) {
    if (!s.available()) { delay(1); continue; }
    size_t n = s.readBytesUntil('\n', buf, sizeof(buf) - 1);
    buf[n] = 0;
    if (!n) continue;

    if (const char* p = strstr(buf, "class=\"tmp\">")) {
      p += 12;
      if (*p == '-' || *p == '+' || isdigit((unsigned char)*p)) {
        wx.temp = parseDec(p);
        gotTemp = true;
      }
    } else if (const char* p = strstr(buf, "class=\"chill\">")) {
      if (const char* q = strchr(p, '(')) {
        ++q;
        if (*q == '-' || *q == '+' || isdigit((unsigned char)*q)) {
          wx.feels = parseDec(q);
          gotFeels = true;
        }
      }
    } else if (const char* p = strstr(buf, "class=\"w-txt\">")) {
      p += 14;
      const char* end = strstr(p, "</li>");
      if (!end) end = p + strlen(p);
      String diff;
      bool inTag = false;
      for (const char* c = p; c < end; ++c) {
        if (*c == '<') { inTag = true; continue; }
        if (*c == '>') { inTag = false; continue; }
        if (!inTag) diff += *c;
      }
      diff.replace("\xE2\x84\x83", "도");
      diff.trim();
      wx.tempDiff = diff;
    } else if (const char* p = strstr(buf, "ic-hm")) {
      if (const char* v = strstr(p, "class=\"val\">")) wx.humidity = atoi(v + 12);
    } else if (const char* p = strstr(buf, "ic-wind")) {
      if (const char* v = strstr(p, "class=\"val\">")) {
        v += 12;
        while (*v && !isdigit((unsigned char)*v) && *v != '-') ++v;
        if (*v) wx.wind = parseDec(v);
      }
    } else if (const char* p = strstr(buf, "rn-hr1")) {
      if (const char* v = strstr(p, "class=\"val\">")) {
        v += 12;
        while (*v == ' ') ++v;
        if (isdigit((unsigned char)*v) && parseDec(v) > 0.0f) rainNow = true;
      }
    } else if (const char* p = strstr(buf, "sunrise")) {
      if (const char* sp = strstr(p, "<span>")) {
        sp += 6;
        if (strlen(sp) >= 5 && sp[2] == ':') wx.sunrise = atoi(sp) * 60 + atoi(sp + 3);
      }
    } else if (const char* p = strstr(buf, "sunset")) {
      if (const char* sp = strstr(p, "<span>")) {
        sp += 6;
        if (strlen(sp) >= 5 && sp[2] == ':') wx.sunset = atoi(sp) * 60 + atoi(sp + 3);
      }
    } else if (strstr(buf, "(PM2.5)")) {
      airKind = 1;
    } else if (strstr(buf, "(PM10)")) {
      airKind = 2;
    } else if (airKind > 0) {
      if (const char* p = strstr(buf, "air-lvv-wrap air-lvv-")) {
        int g = (p[21] >= '0' && p[21] <= '4') ? (p[21] - '0') : 0;
        int16_t v = -1;
        if (const char* q = strstr(buf, "class=\"air-lvv\">")) {
          q += 16;
          if (isdigit((unsigned char)*q)) v = (int16_t)atoi(q);
        }
        if (airKind == 1) { wx.pm25Grade = (int8_t)g; wx.pm25 = v; }
        else if (airKind == 2) { wx.pm10Grade = (int8_t)g; wx.pm10 = v; }
        airKind = 0;
      }
    }
  }
  http.end();
  if (gotTemp && !gotFeels) wx.feels = wx.temp;
  return gotTemp;
}

// ---- KMA RSS (queryDFS.jsp) + optional UltraSrtNcst --------------------------
static bool xmlTag(const char* line, const char* tag, char* out, size_t n) {
  char open[16], close[16];
  snprintf(open, sizeof(open), "<%s>", tag);
  snprintf(close, sizeof(close), "</%s>", tag);
  const char* a = strstr(line, open);
  if (!a) return false;
  a += strlen(open);
  const char* b = strstr(a, close);
  if (!b) return false;
  size_t len = std::min<size_t>(b - a, n - 1);
  memcpy(out, a, len);
  out[len] = 0;
  return true;
}

static int fetchKmaNcst(int nx, int ny) {
  if (cfg.kmaKey.length() < 16) return -1;
  time_t now = time(nullptr);
  if (now < 1600000000) return -1;
  time_t obs = now - 45 * 60 + 9 * 3600;
  struct tm t; gmtime_r(&obs, &t);
  char bdate[16], btime[8];
  snprintf(bdate, sizeof(bdate), "%04u%02u%02u", (unsigned)(t.tm_year + 1900) % 10000,
           (unsigned)(t.tm_mon + 1) % 100, (unsigned)t.tm_mday % 100);
  snprintf(btime, sizeof(btime), "%02u00", (unsigned)t.tm_hour % 24);
  String key = cfg.kmaKey.indexOf('%') >= 0 ? cfg.kmaKey : urlEncode(cfg.kmaKey);
  String url = String(F("http://apis.data.go.kr/1360000/VilageFcstInfoService_2.0/getUltraSrtNcst?serviceKey=")) +
               key + F("&numOfRows=10&pageNo=1&dataType=JSON&base_date=") + bdate +
               F("&base_time=") + btime + F("&nx=") + nx + F("&ny=") + ny;
  JsonDocument filter;
  JsonObject it = filter["response"]["body"]["items"]["item"].add<JsonObject>();
  it["category"] = true; it["obsrValue"] = true;
  JsonDocument doc;
  WiFiClient client; HTTPClient http;
  http.useHTTP10(true); http.setTimeout(6000);
  if (!http.begin(client, url) || http.GET() != 200) { http.end(); return -1; }
  DeserializationError e = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (e) return -1;
  JsonArray items = doc["response"]["body"]["items"]["item"];
  if (items.isNull()) return -1;
  int pty = -1;
  for (JsonObject o : items) {
    const char* cat = o["category"] | "";
    const char* val = o["obsrValue"] | "";
    if (!strcmp(cat, "T1H")) wx.temp = parseDec(val);
    else if (!strcmp(cat, "REH")) wx.humidity = atoi(val);
    else if (!strcmp(cat, "WSD")) wx.wind = parseDec(val);
    else if (!strcmp(cat, "PTY")) pty = atoi(val);
  }
  if (pty > 0) {
    bool isDay = wx.icon.endsWith("d");
    kmaSkyPty(4, pty, isDay, wx.icon, wx.main, wx.desc);
  }
  return pty;
}

static bool fetchKma() {
  int nx = 60, ny = 127;
  String dongCode;
  if (!resolveCity(nx, ny, dongCode)) {
    if (wx.error.isEmpty()) wx.error = F("기상청 격자 범위 밖");
    return false;
  }
  String url = String(F("http://www.kma.go.kr/wid/queryDFS.jsp?gridx=")) + nx + F("&gridy=") + ny;
  WiFiClient client; HTTPClient http;
  if (!httpGet(client, http, url)) return false;

  struct DayAgg {
    bool seen = false;
    float tMax = -999, tMin = 999, tmx = -999, tmn = -999;
    int pop = 0, sky = 1, pty = 0;
    bool hasRep = false;
  } days[3];

  lastRunSlotCnt = 0;

  Stream& s = http.getStream();
  char buf[160], val[32];
  int baseWday = 0;
  bool inData = false, gotCur = false;
  int curHour = 12, curSky = 1, curPty = 0, curPop = 0;
  int sDay = 0, sHour = 0, sSky = 1, sPty = 0, sPop = 0, sReh = 0;
  float sTemp = 0, sTmx = -999, sTmn = -999, sWs = 0;

  uint32_t deadline = millis() + 10000;
  while ((http.connected() || s.available()) && (int32_t)(millis() - deadline) < 0) {
    if (!s.available()) { delay(1); continue; }
    size_t n = s.readBytesUntil('\n', buf, sizeof(buf) - 1);
    buf[n] = 0;
    if (!n) continue;
    if (xmlTag(buf, "tm", val, sizeof(val)) && strlen(val) >= 8) {
      char ds[12];
      snprintf(ds, sizeof(ds), "%.4s-%.2s-%.2s", val, val + 4, val + 6);
      baseWday = weekdayOf(ds);
    } else if (strstr(buf, "<data ")) {
      inData = true; sDay = 0; sHour = 0; sSky = 1; sPty = 0; sPop = 0; sReh = 0;
      sTemp = 0; sTmx = -999; sTmn = -999; sWs = 0;
    } else if (inData) {
      if (xmlTag(buf, "hour", val, sizeof(val))) sHour = atoi(val);
      else if (xmlTag(buf, "day", val, sizeof(val))) sDay = atoi(val);
      else if (xmlTag(buf, "temp", val, sizeof(val))) sTemp = parseDec(val);
      else if (xmlTag(buf, "tmx", val, sizeof(val))) sTmx = parseDec(val);
      else if (xmlTag(buf, "tmn", val, sizeof(val))) sTmn = parseDec(val);
      else if (xmlTag(buf, "sky", val, sizeof(val))) sSky = atoi(val);
      else if (xmlTag(buf, "pty", val, sizeof(val))) sPty = atoi(val);
      else if (xmlTag(buf, "pop", val, sizeof(val))) sPop = atoi(val);
      else if (xmlTag(buf, "ws", val, sizeof(val))) sWs = parseDec(val);
      else if (xmlTag(buf, "reh", val, sizeof(val))) sReh = atoi(val);
      else if (strstr(buf, "</data>")) {
        inData = false;
        if (!gotCur) {
          wx.temp = sTemp; wx.humidity = sReh; wx.wind = sWs;
          curHour = sHour; curSky = sSky; curPty = sPty; curPop = sPop;
          gotCur = true;
        }
        if (sDay == 0 && lastRunSlotCnt < 8) {
          lastRunSlots[lastRunSlotCnt++] = {(int8_t)sHour, (int8_t)sPty, (int8_t)sPop, (int8_t)sReh, sTemp, sWs};
        }
        if (sDay >= 0 && sDay < 3) {
          DayAgg& d = days[sDay];
          d.seen = true;
          if (sTemp > d.tMax) d.tMax = sTemp;
          if (sTemp < d.tMin) d.tMin = sTemp;
          if (sTmx > -900.0f) d.tmx = sTmx;
          if (sTmn > -900.0f) d.tmn = sTmn;
          if (sPop > d.pop) d.pop = sPop;
          if (sPty > 0 && d.pty == 0) { d.pty = sPty; d.sky = sSky; d.hasRep = true; }
          else if (!d.hasRep || sHour == 12 || sHour == 15) {
            if (d.pty == 0) { d.sky = sSky; d.hasRep = true; }
          }
        }
      }
    }
  }
  http.end();
  if (!gotCur) { wx.error = F("날씨 데이터 오류"); return false; }

  wx.tempDiff = "";
  wx.sunrise = -1;
  wx.sunset = -1;
  wx.pm10 = -1; wx.pm25 = -1;
  wx.pm10Grade = 0; wx.pm25Grade = 0;
  bool rainNow = false;
  bool gotLive = fetchKmaCurrent(dongCode, rainNow);
  if (!gotLive) wx.feels = wx.temp;

  time_t now = time(nullptr);
  bool isDay = (curHour >= 6 && curHour < 18);
  if (now > 1600000000) {
    struct tm lt; localtime_r(&now, &lt);
    int m = lt.tm_hour * 60 + lt.tm_min;
    if (wx.sunrise >= 0 && wx.sunset > wx.sunrise) isDay = (m >= wx.sunrise && m < wx.sunset);
    else isDay = (lt.tm_hour >= 6 && lt.tm_hour < 18);
  }
  kmaSkyPty(curSky, curPty, isDay, wx.icon, wx.main, wx.desc);

  Forecast next;
  for (int i = 0; i < 3; ++i) {
    if (!days[i].seen) continue;
    ForecastDay& d = next.days[next.count++];
    d.wday = (baseWday + i) % 7;
    d.today = (i == 0);
    d.hi = days[i].tmx > -900.0f ? days[i].tmx : days[i].tMax;
    d.lo = days[i].tmn > -900.0f ? days[i].tmn : days[i].tMin;
    d.pop = days[i].pop;
    String dummyM, dummyD;
    kmaSkyPty(days[i].sky, days[i].pty, true, d.icon, dummyM, dummyD);
  }
  int ncstPty = fetchKmaNcst(nx, ny);
  if (ncstPty > 0) curPty = ncstPty;
  if (rainNow && curPty == 0) curPty = 1;
  wx.popNow = (int8_t)constrain(curPop, 0, 100);
  lastCurPty = (int8_t)curPty;
  applyRunningScore();
  if (next.count > 0) {
    wx.tempMax = std::max(next.days[0].hi, wx.temp);
    wx.tempMin = std::min(next.days[0].lo, wx.temp);
    next.days[0].hi = wx.tempMax;
    next.days[0].lo = wx.tempMin;
  }
  int comma = cfg.geoName.indexOf(',');
  wx.cityName = comma > 0 ? cfg.geoName.substring(0, comma) : cfg.geoName;
  wx.valid = true; wx.error = ""; wx.version++;
  wx.lastSuccess = millis();
  next.valid = next.count > 0;
  next.lastFetch = millis();
  next.version = fc.version + 1;
  fc = next;
  return true;
}

// ---- Open-Meteo fallback ------------------------------------------------------
static bool fetchOpenMeteo() {
  if (cfg.geoFor != cfg.city || isnan(cfg.lat) || isnan(cfg.lon)) {
    int nx = 0, ny = 0;
    String dummyCode;
    if (!lookupKrCity(cfg.city, cfg.lat, cfg.lon, nx, ny, cfg.geoName, dummyCode)) {
      if (!geocodeOpenMeteo()) return false;
    } else {
      cfg.geoFor = cfg.city;
      cfg.save();
    }
  }
  String url = "http://api.open-meteo.com/v1/forecast?latitude=" + coord(cfg.lat) +
               "&longitude=" + coord(cfg.lon) +
               "&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m,weather_code,is_day"
               "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset"
               "&forecast_days=4&timezone=auto&wind_speed_unit=ms";
  JsonDocument doc;
  if (!httpJson(url, doc)) return false;
  JsonObject cur = doc["current"];
  JsonObject daily = doc["daily"];
  if (cur.isNull() || daily.isNull()) { wx.error = F("날씨 데이터 오류"); return false; }

  int code = cur["weather_code"] | 3;
  bool day = (cur["is_day"] | 1) != 0;
  wx.temp = cur["temperature_2m"] | 0.0f;
  wx.feels = cur["apparent_temperature"] | wx.temp;
  wx.humidity = cur["relative_humidity_2m"] | 0;
  wx.wind = cur["wind_speed_10m"] | 0.0f;
  JsonArray dates = daily["time"], codes = daily["weather_code"], his = daily["temperature_2m_max"],
            los = daily["temperature_2m_min"], pops = daily["precipitation_probability_max"];
  auto minutes = [](const char* iso) -> int16_t {
    return iso && strlen(iso) >= 16 ? atoi(iso + 11) * 60 + atoi(iso + 14) : -1;
  };
  wx.sunrise = minutes(daily["sunrise"][0] | "");
  wx.sunset = minutes(daily["sunset"][0] | "");
  wx.tempMax = his[0] | wx.temp;
  wx.tempMin = los[0] | wx.temp;
  wx.tempDiff = "";
  wx.pm10 = -1; wx.pm25 = -1;
  wx.pm10Grade = 0; wx.pm25Grade = 0;
  int pty = code >= 61 ? 1 : (code >= 51 && code <= 57) ? 5 : 0;
  int pop = pops[0] | 0;
  wx.popNow = (int8_t)constrain(pop, 0, 100);
  lastRunSlotCnt = 0;
  lastCurPty = (int8_t)pty;
  applyRunningScore();
  wmoText(code, wx.main, wx.desc);
  wx.icon = String(wmoIcon(code)) + (day ? "d" : "n");
  int comma = cfg.geoName.indexOf(',');
  wx.cityName = comma > 0 ? cfg.geoName.substring(0, comma) : cfg.geoName;
  wx.valid = true; wx.error = ""; wx.version++;
  wx.lastSuccess = millis();

  Forecast next;
  for (size_t i = 0; i < dates.size() && next.count < FORECAST_DAYS; ++i) {
    ForecastDay& d = next.days[next.count++];
    d.wday = weekdayOf(dates[i] | "");
    d.today = i == 0;
    d.hi = his[i] | 0.0f;
    d.lo = los[i] | 0.0f;
    d.pop = pops[i] | 0;
    d.icon = String(wmoIcon(codes[i] | 3)) + "d";
  }
  next.valid = next.count > 0;
  next.lastFetch = millis();
  next.version = fc.version + 1;
  fc = next;
  return true;
}

bool fetchWeather() {
  wx.lastFetch = millis();
  return cfg.wxProvider == "openmeteo" ? fetchOpenMeteo() : fetchKma();
}

bool locateByIp(float& lat, float& lon) {
  String prevErr = wx.error;
  JsonDocument filter;
  filter["status"] = true; filter["lat"] = true; filter["lon"] = true;
  JsonDocument doc;
  bool ok = httpJson(F("http://ip-api.com/json/?fields=status,lat,lon"), doc, &filter);
  wx.error = prevErr;
  if (!ok) return false;
  if (strcmp(doc["status"] | "", "success") != 0) return false;
  lat = doc["lat"] | NAN;
  lon = doc["lon"] | NAN;
  return !isnan(lat) && !isnan(lon);
}
