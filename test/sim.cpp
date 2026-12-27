// The clock's brain and display on a PC, for the preview and the page tests. Built as a shared library.
#include "api.h"
#include "display.h"
#include "synth.h"
#include <cstring>
#include <map>

static App *app;
static Display *display;
static std::string reply;

extern "C" {
void sim_begin(int64_t ms) {
  delete app; delete display;
  app = new App();
  display = new Display();
  memset(app->alarms, 0, sizeof(app->alarms));
  settingsDefaults(app->cfg);
  strcpy(app->cfg.apName, "MatrixClock-7C3A");
  strcpy(app->cfg.apPass, "k7m2pq9x");
  app->begin(Running(), false, ms);
  display->begin(ms);
}
const uint32_t *sim_draw(int64_t ms, int64_t epoch) { app->tick(ms, (time_t)epoch); display->draw(*app); return app->frame.row; }
void sim_net(int state, const char *ssid, const char *ip) { app->net = (NetState)state; if (*ssid) strcpy(app->cfg.wifiSsid, ssid); app->ip = ip; app->signal = -58; }
void sim_weather(float t, float feels, float hi, float lo, int code, int day, int64_t at) {
  app->weather.ok = true; app->weather.tempC = t; app->weather.feelsC = feels; app->weather.highC = hi; app->weather.lowC = lo;
  app->weather.code = code; app->weather.day = day; app->weather.readAt = at;
}
void sim_touch(int sensor, int hold) { app->touch(sensor, hold ? PRESS_HOLD : PRESS_TAP); }
void sim_sound(int problems) { app->soundCheck = (app->soundCheck & ~SOUND_BITS) + SOUND_BITS + 1 + problems; }
void sim_restart() { app->restartPressed(); }
int  sim_wants(int what) {   // reads and clears what the hardware side would pick up
  int v = 0;
  if (what == 0) { v = app->wantConnect; app->wantConnect = false; }
  if (what == 1) { v = app->scan == JOB_WANTED; if (v) app->scan = JOB_BUSY; }
  if (what == 2) { v = app->places == JOB_WANTED; if (v) app->places = JOB_BUSY; }
  if (what == 3) { v = app->wantTime; app->wantTime = 0; }
  if (what == 5) { v = app->wantCheck ? 1 + app->wantInstall : 0; app->wantCheck = app->wantInstall = false; }
  if (what == 4) { v = app->wantSound; app->wantSound = -1; }
  return v;
}
void sim_networks(const char *names) {   // one per line
  app->networks.clear();
  int s = -48;
  std::string one;
  for (const char *p = names;; p++) { if (*p && *p != '\n') { one += *p; continue; } if (!one.empty()) app->networks.push_back({one, s -= 9, one[0] == 'G'}); one.clear(); if (!*p) break; }
  app->scan = JOB_DONE;
}
void sim_update(int phase, int percent, int build, const char *problem) {
  app->updates.phase = (UpdatePhase)phase; app->updates.percent = percent; app->updates.latest.build = build; app->updates.checkedAt = app->clock; app->updates.problem = *problem ? "The last version didn't work, so the clock went back to this one." : "";
}
void sim_places(const char *json) { app->placesFound = placesParse(json); app->places = JOB_DONE; }
// fields: name\1value\2name\1value...
int sim_api(int post, const char *path, const char *fields, int fromPage) {
  std::map<std::string, std::string> m;
  std::string k, v; bool inValue = false;
  for (const char *p = fields;; p++) {
    if (*p == 1) inValue = true;
    else if (*p == 2 || !*p) { if (!k.empty()) m[k] = v; k.clear(); v.clear(); inValue = false; if (!*p) break; }
    else (inValue ? v : k) += *p;
  }
  Reply r = apiHandle(*app, post, path, [&](const char *n, std::string &out) { auto i = m.find(n); if (i == m.end()) return false; out = i->second; return true; }, fromPage);
  reply = r.body;
  return r.status;
}
const char *sim_reply() { return reply.c_str(); }
}
