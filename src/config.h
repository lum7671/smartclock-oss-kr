#pragma once
#include <Arduino.h>

// Persistent configuration. Mirrors the stock /config JSON keys so the existing
// web UI (and expectations) line up. Stored at /config.json in LittleFS.
struct Config {
  String ssid;
  String password;
  String city        = "서울";
  String ntp         = "pool.ntp.org";
  // Open-Meteo works from coordinates. The city is geocoded once and the result
  // cached here; geoFor records which city string it belongs to.
  float  lat = 37.5665f, lon = 126.9780f;
  String geoName = "서울", geoFor = "서울";
  String dongCode;
  int    timezoneMin = 540;          // minutes offset (stock stores minutes)
  // POSIX TZ rule, so daylight saving switches automatically. Takes precedence over
  // timezoneMin; empty means "fixed timezoneMin offset" (stock behaviour).
  String tz          = "KST-9";   // Seoul (Korea Standard Time)
  String wxProvider  = "kma";     // "kma" or "openmeteo"
  String kmaKey;                  // optional data.go.kr service key for ultra-short obs
  bool   celsius     = true;
  bool   hour12      = true;
  bool   mile        = false;
  int    theme       = 0;            // 0=Classic 1=Weather 2=Photo 3=Dial 4=Simple 5=Forecast 6=Flip
  int    themeInterval = 10;         // seconds; 0 = no rotation
  int    faceMask    = 0xff;         // bit n set = face n takes part in rotation
  int    brightness  = 60;           // 0..100
  bool   nightMode   = true;
  bool   nightAuto   = false;          // dim from sunset to sunrise instead of fixed hours
  int    nightBrightness = 15;       // 0..100
  int    startHour   = 23;           // night start
  int    stopHour    = 7;            // night end
  uint16_t color1 = 0xFD44;          // RGB565 accents: time and hands (amber #FFA826)
  uint16_t color2 = 0x6DBF;          // date and highlights (soft blue #6AB7FF)
  uint16_t color3 = 0x4ED4;          // weather (mint #4CD9A0)
  // Photos: seconds per photo, and names left out of the slideshow ("|a.jpg|b.jpg|").
  int    photoInterval = 60;
  bool   photoClock = true;          // the time pill on the Photo face
  String photoOff;
  String customFace;                 // the custom face shown when theme is FACE_CUSTOM
  // Integrations, all off by default (settings page, Integrations card).
  bool   facesApi = false;           // custom faces over HTTP (and MQTT when that is on)
  bool   haCompat = false;           // stock SD Pro photo API for geekmagic-hacs; no sign-in
  bool   mqttOn   = false;           // MQTT with Home Assistant discovery
  String mqttHost, mqttUser, mqttPass, mqttBase;   // mqttBase "" = the hostname
  int    mqttPort = 1883;
  String apiKey;                     // for scripts calling the faces API; never exported

  // Running weather criteria (FACE_RUNNING). Rain/snow and PM10/PM2.5 bad+ always mark bad.
  bool   runUseFeels = true;         // true = feels-like temp, false = actual temp
  int8_t runMinTemp  = 0;            // cold limit (C): at or below -> bad
  int8_t runOptMin   = 10;           // optimal range low (C)
  int8_t runOptMax   = 18;           // optimal range high (C)
  int8_t runMaxTemp  = 27;           // heat limit (C): at or above -> bad
  int8_t runWindMax  = 5;            // wind caution threshold (m/s)

  bool load();
  bool save();
};

extern Config cfg;   // defined in main.cpp
