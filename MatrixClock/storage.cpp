#include "storage.h"
#include <Preferences.h>
#include <string.h>

static const char *NS = "matrixclock";

static void loadText(Preferences &p, const char *key, char *dst, size_t len) {
  if (!p.isKey(key)) return;
  copyText(dst, len, p.getString(key, "").c_str());
}

void storageLoad(App &app, Running &running) {
  Settings &s = app.cfg;
  settingsDefaults(s);
  memset(app.alarms, 0, sizeof(app.alarms));
  Preferences p;
  if (!p.begin(NS, true)) return;   // nothing saved yet
  loadText(p, "ssid", s.wifiSsid, sizeof(s.wifiSsid));
  loadText(p, "pass", s.wifiPass, sizeof(s.wifiPass));
  loadText(p, "apName", s.apName, sizeof(s.apName));
  loadText(p, "apPass", s.apPass, sizeof(s.apPass));
  loadText(p, "place", s.place, sizeof(s.place));
  loadText(p, "zoneName", s.zoneName, sizeof(s.zoneName));
  loadText(p, "zone", s.zone, sizeof(s.zone));
  s.lat             = p.getFloat("lat", s.lat);
  s.lon             = p.getFloat("lon", s.lon);
  s.clock24         = p.getBool("clock24", s.clock24);
  s.fahrenheit      = p.getBool("fahr", s.fahrenheit);
  s.brightness      = p.getUChar("bright", s.brightness);
  s.nightOn         = p.getBool("nightOn", s.nightOn);
  s.nightBrightness = p.getUChar("nightBr", s.nightBrightness);
  s.nightFrom       = p.getUShort("nightFrom", s.nightFrom);
  s.nightTo         = p.getUShort("nightTo", s.nightTo);
  s.volume          = p.getUChar("volume", s.volume);
  s.snoozeMinutes   = p.getUChar("snooze", s.snoozeMinutes);
  s.showTemp        = p.getBool("showTemp", s.showTemp);
  s.showWeather     = p.getBool("showWx", s.showWeather);
  s.showDate        = p.getBool("showDate", s.showDate);
  s.upsideDown      = p.getBool("upside", s.upsideDown);
  s.otherPanel      = p.getBool("panel", s.otherPanel);
  s.swapTouch       = p.getBool("swap", s.swapTouch);
  s.autoUpdate      = p.getBool("autoUpdate", s.autoUpdate);
  settingsCheck(s);
  // Alarms saved by a version with a different layout are left out instead of being misread.
  if (p.getBytesLength("alarms") == sizeof(app.alarms)) p.getBytes("alarms", app.alarms, sizeof(app.alarms));
  if (p.getBytesLength("running") == sizeof(running)) p.getBytes("running", &running, sizeof(running));
  p.end();
}

void storageSave(const App &app, uint8_t what) {
  Preferences p;
  if (!what || !p.begin(NS, false)) return;
  const Settings &s = app.cfg;
  if (what & SAVE_SETTINGS) {
    p.putString("ssid", s.wifiSsid);
    p.putString("pass", s.wifiPass);
    p.putString("apName", s.apName);
    p.putString("apPass", s.apPass);
    p.putString("place", s.place);
    p.putString("zoneName", s.zoneName);
    p.putString("zone", s.zone);
    p.putFloat("lat", s.lat);
    p.putFloat("lon", s.lon);
    p.putBool("clock24", s.clock24);
    p.putBool("fahr", s.fahrenheit);
    p.putUChar("bright", s.brightness);
    p.putBool("nightOn", s.nightOn);
    p.putUChar("nightBr", s.nightBrightness);
    p.putUShort("nightFrom", s.nightFrom);
    p.putUShort("nightTo", s.nightTo);
    p.putUChar("volume", s.volume);
    p.putUChar("snooze", s.snoozeMinutes);
    p.putBool("showTemp", s.showTemp);
    p.putBool("showWx", s.showWeather);
    p.putBool("showDate", s.showDate);
    p.putBool("upside", s.upsideDown);
    p.putBool("panel", s.otherPanel);
    p.putBool("swap", s.swapTouch);
    p.putBool("autoUpdate", s.autoUpdate);
  }
  if (what & SAVE_ALARMS) p.putBytes("alarms", app.alarms, sizeof(app.alarms));
  if (what & SAVE_RUNNING) p.putBytes("running", &app.saved, sizeof(app.saved));
  p.end();
}

void storageErase() {
  Preferences p;
  if (!p.begin(NS, false)) return;
  p.clear();
  p.end();
}
