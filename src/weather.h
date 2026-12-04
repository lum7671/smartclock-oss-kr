#pragma once
#include <Arduino.h>
#include <time.h>

// Weather state shared by the web API and the clock faces, filled from Open-Meteo.
// Icons use OpenWeatherMap-style codes ("10d"), mapped from WMO weather codes.
struct Weather {
  bool valid = false;
  float temp = 0, feels = 0, tempMin = 0, tempMax = 0, wind = 0;   // metric: C, m/s
  int humidity = 0, pressure = 0, clouds = 0;
  int16_t pm10 = -1, pm25 = -1;       // ug/m3, -1 unknown
  int8_t  pm10Grade = 0, pm25Grade = 0;  // 0=unknown, 1=좋음, 2=보통, 3=나쁨, 4=매우나쁨
  int8_t  runScore = -1;       // 0..100, -1 unknown
  int8_t  runGrade = -1;       // 0=안 좋음, 1=별로 안 좋음, 2=좋음, 3=최적, -1=unknown
  int8_t  runBestHour = -1;    // end hour of best 3h slot today (6..24), -1=none
  int8_t  runBestScore = -1;   // 0..100 score of best slot today
  int8_t  popNow = 0;          // current/nearest precipitation probability (%)
  String main, desc, icon, cityName, tempDiff;
  int16_t sunrise = -1, sunset = -1;   // today, minutes after local midnight; -1 unknown
  String error;                        // last failure, for the page and the faces
  uint32_t lastFetch = 0;              // millis() of the last attempt
  uint32_t lastSuccess = 0;            // millis() of the last successful fetch
  uint32_t version = 0;                // bumped on every successful fetch
};

constexpr int FORECAST_DAYS = 4;
struct ForecastDay {
  int wday = 0;          // 0 = Sunday
  bool today = false;
  float lo = 0, hi = 0;  // C
  int pop = 0;           // highest chance of precipitation, %
  String icon;
};
struct Forecast {
  bool valid = false;
  int count = 0;
  ForecastDay days[FORECAST_DAYS];
  uint32_t lastFetch = 0;
  uint32_t version = 0;
};

extern Weather wx;
extern Forecast fc;

// Current conditions and the forecast in one request, geocoding the city first
// if it changed.
bool fetchWeather();
void recalcRunningIndex();
bool locateByIp(float& lat, float& lon);
