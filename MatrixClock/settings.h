// Everything that must survive a restart. Loading and saving is in storage.cpp.
#pragma once
#include <stdint.h>

struct Settings {
  char     wifiSsid[33], wifiPass[65];   // home Wi-Fi
  char     apName[33], apPass[65];       // the clock's own Wi-Fi
  char     place[41];                    // where the weather is for
  float    lat, lon;
  char     zoneName[41];                 // like America/Edmonton, for the page
  char     zone[48];                     // the same zone as rules the chip understands
  bool     clock24;
  bool     fahrenheit;
  uint8_t  brightness;                   // 0..MAX_BRIGHTNESS
  bool     nightOn;
  uint8_t  nightBrightness;
  uint16_t nightFrom, nightTo;           // minutes of the day
  uint8_t  volume;                       // 0..100
  uint8_t  snoozeMinutes;
  bool     showTemp, showWeather, showDate;
  bool     upsideDown;                   // turns the picture round
  bool     otherPanel;                   // for matrix boards wired unlike the common FC-16
  bool     autoUpdate;                   // install new versions from GitHub by itself
  bool     swapTouch;                    // sensor 1 on the right instead of the left
};

inline void copyText(char *dst, int len, const char *src) {   // cuts between letters, never inside one
  int n = 0;
  while (src && src[n] && n < len - 1) n++;
  if (src && src[n]) while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80) n--;
  for (int i = 0; i < n; i++) dst[i] = src[i];
  dst[n] = '\0';
}

void settingsDefaults(Settings &s);
void settingsCheck(Settings &s);         // pulls anything out of range back in
