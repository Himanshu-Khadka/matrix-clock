#include "settings.h"
#include "config.h"
#include <string.h>

void settingsDefaults(Settings &s) {
  memset(&s, 0, sizeof(s));
  copyText(s.place, sizeof(s.place), "Edmonton");
  s.lat = 53.55f;
  s.lon = -113.47f;
  copyText(s.zoneName, sizeof(s.zoneName), "America/Edmonton");
  copyText(s.zone, sizeof(s.zone), "CST6");   // Alberta stopped changing its clocks in November 2026: UTC-6 all year
  s.clock24 = false;
  s.fahrenheit = false;
  s.brightness = 3;
  s.nightOn = true;
  s.nightBrightness = 0;
  s.nightFrom = 22 * 60;
  s.nightTo = 7 * 60;
  s.volume = 60;
  s.snoozeMinutes = 5;
  s.showTemp = true;
  s.showWeather = true;
  s.showDate = false;
  s.autoUpdate = true;
}

void settingsCheck(Settings &s) {
  if (s.brightness > MAX_BRIGHTNESS) s.brightness = MAX_BRIGHTNESS;
  if (s.nightBrightness > MAX_BRIGHTNESS) s.nightBrightness = MAX_BRIGHTNESS;
  if (s.nightFrom >= 1440) s.nightFrom = 22 * 60;
  if (s.nightTo >= 1440) s.nightTo = 7 * 60;
  if (s.volume > 100) s.volume = 100;
  if (s.snoozeMinutes < 1) s.snoozeMinutes = 1;
  if (s.snoozeMinutes > 60) s.snoozeMinutes = 60;
  if (!(s.lat >= -90 && s.lat <= 90)) s.lat = 0;
  if (!(s.lon >= -180 && s.lon <= 180)) s.lon = 0;
  if (!s.zone[0]) copyText(s.zone, sizeof(s.zone), "UTC0");
}
