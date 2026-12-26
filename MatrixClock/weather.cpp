#include "weather.h"
#include "json.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

std::string weatherUrl(float lat, float lon) {
  char b[260];
  snprintf(b, sizeof(b),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,apparent_temperature,weather_code,is_day"
           "&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1", lat, lon);
  return b;
}

bool weatherParse(const char *json, Weather &out) {
  const char *now = jsonFind(json, "current");
  const char *daily = jsonFind(json, "daily");
  double t, feels, code, day, high, low;
  if (!jsonNumber(jsonFind(now, "temperature_2m"), t) || !jsonNumber(jsonFind(now, "weather_code"), code)) return false;
  if (!jsonNumber(jsonFind(now, "apparent_temperature"), feels)) feels = t;
  if (!jsonNumber(jsonFind(now, "is_day"), day)) day = 1;
  if (!jsonNumber(jsonNext(jsonFind(daily, "temperature_2m_max")), high)) high = t;
  if (!jsonNumber(jsonNext(jsonFind(daily, "temperature_2m_min")), low)) low = t;
  out.ok = true;
  out.tempC = t;
  out.feelsC = feels;
  out.highC = high;
  out.lowC = low;
  out.code = (int)code;
  out.day = day != 0;
  return true;
}

Sky weatherSky(int c) {
  if (c <= 1) return SKY_CLEAR;
  if (c == 2) return SKY_PARTLY;
  if (c == 3) return SKY_CLOUDY;
  if (c == 45 || c == 48) return SKY_FOG;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return SKY_SNOW;
  if (c >= 95) return SKY_STORM;
  return SKY_RAIN;
}

const char *weatherWords(int c) {
  switch (c) {
    case 0:  return "Clear";
    case 1:  return "Mostly clear";
    case 2:  return "Partly cloudy";
    case 3:  return "Cloudy";
    case 45: return "Fog";
    case 48: return "Freezing fog";
    case 51: case 53: case 55: return "Drizzle";
    case 56: case 57: return "Freezing drizzle";
    case 61: return "Light rain";
    case 63: return "Rain";
    case 65: return "Heavy rain";
    case 66: case 67: return "Freezing rain";
    case 71: return "Light snow";
    case 73: return "Snow";
    case 75: return "Heavy snow";
    case 77: return "Snow grains";
    case 80: case 81: return "Showers";
    case 82: return "Heavy showers";
    case 85: return "Snow showers";
    case 86: return "Heavy snow showers";
    case 95: case 97: return "Thunderstorm";
    case 96: case 99: return "Thunder and hail";
  }
  return "Weather";
}

int shownDegrees(float c, bool f) { return (int)lroundf(f ? c * 9 / 5 + 32 : c); }

std::string placesUrl(const char *search) {
  std::string u = "https://geocoding-api.open-meteo.com/v1/search?count=6&language=en&format=json&name=";
  for (; *search; search++) {
    unsigned char c = (unsigned char)*search;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.') u += (char)c;
    else { char b[4]; snprintf(b, sizeof(b), "%%%02X", c); u += b; }
  }
  return u;
}

std::string placesParse(const char *json) {
  std::string o = "[";
  for (const char *p = jsonNext(jsonFind(json, "results")); p; p = jsonNext(p)) {
    char name[41], area[41], country[41], zone[41], numbers[64];
    double lat, lon;
    if (!jsonText(jsonFind(p, "name"), name, sizeof(name))) continue;
    if (!jsonNumber(jsonFind(p, "latitude"), lat) || !jsonNumber(jsonFind(p, "longitude"), lon)) continue;
    jsonText(jsonFind(p, "admin1"), area, sizeof(area));
    jsonText(jsonFind(p, "country"), country, sizeof(country));
    jsonText(jsonFind(p, "timezone"), zone, sizeof(zone));
    if (o.size() > 1) o += ",";
    snprintf(numbers, sizeof(numbers), ",\"lat\":%.4f,\"lon\":%.4f}", lat, lon);
    o += "{\"name\":" + jsonQuote(name) + ",\"area\":" + jsonQuote(area) + ",\"country\":" + jsonQuote(country) +
         ",\"zone\":" + jsonQuote(zone) + numbers;
  }
  return o + "]";
}
