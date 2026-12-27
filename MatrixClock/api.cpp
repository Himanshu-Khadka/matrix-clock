#include "api.h"
#include "config.h"
#include "json.h"
#include "synth.h"
#include "version.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------- building the reply ----------

struct Object {
  std::string s = "{";
  Object &raw(const char *k, const std::string &v) { if (s.size() > 1) s += ','; s += '"'; s += k; s += "\":"; s += v; return *this; }
  Object &text(const char *k, const char *v) { return raw(k, jsonQuote(v)); }
  Object &num(const char *k, long long v) { return raw(k, std::to_string(v)); }
  Object &dec(const char *k, float v, int places) { char b[24]; snprintf(b, sizeof(b), "%.*f", places, v); return raw(k, b); }
  Object &flag(const char *k, bool v) { return raw(k, v ? "true" : "false"); }
  std::string end() { return s + "}"; }
};

static const char *const JOB_NAMES[] = {"idle", "busy", "busy", "done", "failed"};

static std::string soundWords(uint32_t check) {
  if (check & SOUND_NO_START) return "The clock couldn't start its audio output. Press the restart button and try again.";
  if (check & SOUND_NO_FLOW) return "The clock's audio output stopped. Press the restart button and try again.";
  if (check & SOUND_BITS) {
    std::string pins;
    if (check & SOUND_BCLK_STUCK) pins += ", BCLK (GPIO " + std::to_string(PIN_AMP_BCLK) + ")";
    if (check & SOUND_LRC_STUCK)  pins += ", LRC (GPIO " + std::to_string(PIN_AMP_LRC) + ")";
    if (check & SOUND_DIN_STUCK)  pins += ", DIN (GPIO " + std::to_string(PIN_AMP_DIN) + ")";
    return "Stuck: " + pins.substr(2) + ". Look for a wire or solder joint that touches GND, 3V3 or its neighbour.";
  }
  if (!check) return "";
  return "The sound is leaving the clock's board. If you hear nothing, check the amp: SD joined to 3V3, 5V on VIN, GND, "
         "then BCLK, LRC and DIN, and the speaker on + and -.";
}

static std::string state(const App &a) {
  static const char *const NETS[] = {"none", "connecting", "online", "failed"};
  static const char *const TIMERS[] = {"idle", "running", "paused"};
  static const char *const RINGS[] = {"", "alarm", "timer"};
  const Settings &c = a.cfg;

  std::string frame;
  char hex[9];
  for (int y = 0; y < H; y++) { snprintf(hex, sizeof(hex), "%08lx", (unsigned long)a.frame.row[y]); frame += hex; }

  std::string clock;
  int today = -1;
  if (a.clock) {
    struct tm t;
    localtime_r(&a.clock, &t);
    clock = a.clockText(t.tm_hour, t.tm_min, true);
    today = t.tm_wday;
  }

  Object wifi;
  wifi.text("name", c.wifiSsid).text("state", NETS[a.net]).text("ip", a.ip.c_str()).num("signal", a.signal).flag("hasPass", c.wifiPass[0]);

  Object wx;
  bool fresh = a.weather.ok && (!a.clock || a.clock - a.weather.readAt < WEATHER_STALE_S);
  wx.flag("ok", fresh);
  if (fresh) {
    wx.num("now", shownDegrees(a.weather.tempC, c.fahrenheit)).num("feels", shownDegrees(a.weather.feelsC, c.fahrenheit))
      .num("high", shownDegrees(a.weather.highC, c.fahrenheit)).num("low", shownDegrees(a.weather.lowC, c.fahrenheit))
      .text("words", weatherWords(a.weather.code));
  }

  Object timer;
  timer.text("state", TIMERS[a.timer.state]).num("left", a.timer.secondsLeft(a.now)).num("total", a.timer.total);

  std::string alarms = "[";
  for (int i = 0; i < MAX_ALARMS; i++) {
    const Alarm &m = a.alarms[i];
    if (!m.used) continue;
    if (alarms.size() > 1) alarms += ',';
    alarms += Object().num("id", i).flag("on", m.on).num("hour", m.hour).num("minute", m.minute).num("days", m.days)
              .num("sound", m.sound).text("label", m.label).end();
  }
  alarms += "]";

  int which = 0;
  time_t next = a.clock ? nextAlarm(a.clock, a.alarms, MAX_ALARMS, &which) : 0;

  std::string sounds = "[";
  for (int i = 0; i < SOUND_COUNT; i++) { if (i) sounds += ','; sounds += jsonQuote(soundName(i)); }
  sounds += "]";

  static const char *const PHASES[] = {"idle", "checking", "loading", "ready", "failed"};
  const Updates &u = a.updates;
  Object update;
  update.text("phase", PHASES[u.phase]).num("percent", u.percent).text("repo", FW_REPO).flag("own", FW_BUILD == 0)
        .text("latest", u.latest.build ? versionText(u.latest.build).c_str() : "").flag("available", a.newVersion())
        .num("checkedAgo", u.checkedAt && a.clock ? (long long)(a.clock - u.checkedAt) : -1).text("problem", u.problem.c_str());

  Object cfg;
  cfg.text("apName", c.apName).text("apPass", c.apPass).text("place", c.place).text("zoneName", c.zoneName)
     .flag("clock24", c.clock24).flag("fahrenheit", c.fahrenheit).num("brightness", c.brightness).num("maxBrightness", MAX_BRIGHTNESS)
     .flag("nightOn", c.nightOn).num("nightBrightness", c.nightBrightness).num("nightFrom", c.nightFrom).num("nightTo", c.nightTo)
     .num("volume", c.volume).num("snoozeMinutes", c.snoozeMinutes).flag("showTemp", c.showTemp).flag("showWeather", c.showWeather)
     .flag("showDate", c.showDate).flag("upsideDown", c.upsideDown).flag("otherPanel", c.otherPanel).flag("swapTouch", c.swapTouch)
     .flag("autoUpdate", c.autoUpdate);

  return Object().text("version", versionText(FW_BUILD).c_str()).text("frame", frame.c_str()).text("clock", clock.c_str()).num("today", today)
      .raw("wifi", wifi.end()).raw("weather", wx.end()).raw("timer", timer.end())
      .text("ringing", RINGS[a.ringing]).text("ringLabel", a.ringing == RING_ALARM ? a.alarms[a.ringAlarm].label : "")
      .num("snoozeLeft", a.snoozeAt ? (a.snoozeAt - a.now + 999) / 1000 : 0)
      .num("nextAlarm", next ? which : -1).num("nextIn", next ? (long long)(next - a.clock) : 0)
      .raw("alarms", alarms).num("maxAlarms", MAX_ALARMS).raw("sounds", sounds)
      .raw("sound", Object().num("count", a.soundCheck / (SOUND_BITS + 1)).flag("ok", !(a.soundCheck & SOUND_BITS)).text("text", soundWords(a.soundCheck).c_str()).end()).raw("update", update.end()).raw("cfg", cfg.end()).end();
}

// ---------- reading what the page sent ----------

struct Form {
  const Args &args;
  bool number(const char *name, long &out, long lo, long hi) const {
    std::string v;
    if (!args(name, v) || v.empty()) return false;
    char *end;
    long n = strtol(v.c_str(), &end, 10);
    if (*end) return false;
    out = n < lo ? lo : n > hi ? hi : n;
    return true;
  }
  template <typename T> bool set(const char *name, T &field, long lo, long hi) const {
    long n;
    if (!number(name, n, lo, hi)) return false;
    field = (T)n;
    return true;
  }
  bool flag(const char *name, bool &field) const { long n; if (!number(name, n, 0, 1)) return false; field = n; return true; }
};

static Reply done(const App &a) { return {200, state(a)}; }
static Reply refuse(const char *why) { return {400, "{\"error\":" + jsonQuote(why) + "}"}; }

static bool zoneLooksRight(const std::string &z) {
  if (z.size() < 3 || z.size() > 46) return false;
  for (char ch : z) if (!isalnum((unsigned char)ch) && !strchr("<>+-,./:", ch)) return false;
  return true;
}

static Reply saveAlarm(App &a, const Form &f) {
  long id = -1, hour, minute;
  f.number("id", id, -1, MAX_ALARMS - 1);
  if (id < 0) for (int i = 0; i < MAX_ALARMS && id < 0; i++) if (!a.alarms[i].used) id = i;
  if (id < 0) return refuse("All alarm places are in use. Delete one first.");
  Alarm m = a.alarms[id];
  if (!m.used) { memset(&m, 0, sizeof(m)); m.on = true; }
  if (f.number("hour", hour, 0, 23)) m.hour = hour;
  else if (!m.used) return refuse("Pick a time for the alarm.");
  if (f.number("minute", minute, 0, 59)) m.minute = minute;
  else if (!m.used) return refuse("Pick a time for the alarm.");
  f.set("days", m.days, 0, 127);
  f.set("sound", m.sound, 0, SOUND_COUNT - 1);
  f.flag("on", m.on);
  std::string label;
  if (f.args("label", label)) copyText(m.label, sizeof(m.label), label.c_str());
  m.used = true;
  m.lastFired = 0;
  if (a.clock) {                       // set for this very minute: that means the next one, not now
    uint32_t local = localMinute(a.clock);
    if ((int)(local % 1440) == m.hour * 60 + m.minute) m.lastFired = local;
  }
  a.alarms[id] = m;
  a.dirty |= SAVE_ALARMS;
  return done(a);
}

static Reply saveSettings(App &a, const Form &f) {
  Settings s = a.cfg;
  std::string v;
  f.flag("clock24", s.clock24);
  f.flag("fahrenheit", s.fahrenheit);
  f.set("brightness", s.brightness, 0, MAX_BRIGHTNESS);
  f.flag("nightOn", s.nightOn);
  f.set("nightBrightness", s.nightBrightness, 0, MAX_BRIGHTNESS);
  f.set("nightFrom", s.nightFrom, 0, 1439);
  f.set("nightTo", s.nightTo, 0, 1439);
  f.set("volume", s.volume, 0, 100);
  f.set("snoozeMinutes", s.snoozeMinutes, 1, 60);
  f.flag("showTemp", s.showTemp);
  f.flag("showWeather", s.showWeather);
  f.flag("showDate", s.showDate);
  f.flag("upsideDown", s.upsideDown);
  f.flag("otherPanel", s.otherPanel);
  f.flag("swapTouch", s.swapTouch);
  f.flag("autoUpdate", s.autoUpdate);

  bool newPlace = false, newZone = false;
  std::string lat, lon;
  if (f.args("lat", lat) && f.args("lon", lon) && f.args("place", v)) {
    s.lat = atof(lat.c_str());
    s.lon = atof(lon.c_str());
    copyText(s.place, sizeof(s.place), v.c_str());
    newPlace = true;
  }
  if (f.args("zone", v)) {
    if (!zoneLooksRight(v)) return refuse("That time zone isn't one the clock knows.");
    copyText(s.zone, sizeof(s.zone), v.c_str());
    if (f.args("zoneName", v)) copyText(s.zoneName, sizeof(s.zoneName), v.c_str());
    newZone = strcmp(s.zone, a.cfg.zone) != 0;
  }
  settingsCheck(s);
  a.cfg = s;
  a.dirty |= SAVE_SETTINGS;
  if (newZone) a.useZone();
  if (newPlace) { a.weather.ok = false; a.wantWeather = true; }
  return done(a);
}

static Reply saveWifi(App &a, const Form &f) {
  std::string name, pass;
  if (!f.args("name", name) || name.empty()) return refuse("Pick a Wi-Fi network first.");
  if (name.size() > 32) return refuse("That network name is too long.");
  bool sent = f.args("pass", pass);
  if (sent && !pass.empty() && (pass.size() < 8 || pass.size() > 64)) return refuse("Wi-Fi passwords have 8 to 63 characters.");
  bool same = name == a.cfg.wifiSsid;
  copyText(a.cfg.wifiSsid, sizeof(a.cfg.wifiSsid), name.c_str());
  if (sent || !same) copyText(a.cfg.wifiPass, sizeof(a.cfg.wifiPass), pass.c_str());
  a.dirty |= SAVE_SETTINGS;
  a.wantConnect = true;
  a.net = NET_CONNECTING;
  a.connectCount++;
  return done(a);
}

static Reply saveAp(App &a, const Form &f) {
  std::string name, pass;
  if (!f.args("name", name) || name.empty() || name.size() > 32) return refuse("The name needs 1 to 32 characters.");
  if (!f.args("pass", pass) || pass.size() < 8 || pass.size() > 63) return refuse("The password needs 8 to 63 characters.");
  copyText(a.cfg.apName, sizeof(a.cfg.apName), name.c_str());
  copyText(a.cfg.apPass, sizeof(a.cfg.apPass), pass.c_str());
  a.dirty |= SAVE_SETTINGS;
  a.wantNewAp = true;
  return done(a);
}

Reply apiHandle(App &a, bool post, const std::string &path, const Args &args, bool fromPage) {
  Form f{args};
  long n = 0;
  std::string v;

  if (!post) {
    if (path == "/api/state") return done(a);
    if (path == "/api/networks") {
      std::string list = "[";
      for (const FoundWifi &w : a.networks) {
        if (list.size() > 1) list += ',';
        list += Object().text("name", w.name.c_str()).num("signal", w.signal).flag("open", w.open).end();
      }
      return {200, Object().text("state", JOB_NAMES[a.scan]).raw("list", list + "]").end()};
    }
    if (path == "/api/places") return {200, Object().text("state", JOB_NAMES[a.places]).raw("list", a.placesFound).end()};
    return {404, "{\"error\":\"Not found\"}"};
  }

  if (!fromPage) return {403, "{\"error\":\"Only the clock's own page can change things.\"}"};

  if (path == "/api/alarm") return saveAlarm(a, f);
  if (path == "/api/alarm/delete") {
    if (!f.number("id", n, 0, MAX_ALARMS - 1)) return refuse("Which alarm?");
    memset(&a.alarms[n], 0, sizeof(Alarm));
    if (a.ringAlarm == n && (a.ringing == RING_ALARM || a.snoozeAt)) a.stopRinging();
    a.dirty |= SAVE_ALARMS;
    return done(a);
  }
  if (path == "/api/timer") {
    if (!args("do", v)) return refuse("Do what with the timer?");
    if (v == "start") { if (!f.number("seconds", n, 0, MAX_TIMER_S) || n < 1) return refuse("Set a time for the timer."); a.timerStart(n); }
    else if (v == "add") { if (f.number("seconds", n, 1, MAX_TIMER_S)) a.timerAdd(n); }
    else if (v == "pause") a.timerPause();
    else if (v == "resume") a.timerResume();
    else if (v == "cancel") a.timerCancel();
    else return refuse("Do what with the timer?");
    return done(a);
  }
  if (path == "/api/stop")     { a.stopRinging(); return done(a); }
  if (path == "/api/snooze")   { a.snooze(); return done(a); }
  if (path == "/api/settings") return saveSettings(a, f);
  if (path == "/api/wifi")     return saveWifi(a, f);
  if (path == "/api/ap")       return saveAp(a, f);
  if (path == "/api/scan")     { if (a.scan != JOB_BUSY) a.scan = JOB_WANTED; return {200, "{}"}; }
  if (path == "/api/places") {
    if (!args("search", v) || v.size() < 2 || v.size() > 60) return refuse("Type at least two letters.");
    if (a.net != NET_ONLINE) return refuse("Connect the clock to your home Wi-Fi first, then search.");
    if (a.places == JOB_BUSY) return refuse("Still searching. Try again in a moment.");
    a.placesSearch = v;
    a.placesFound = "[]";
    a.places = JOB_WANTED;
    return {200, "{}"};
  }
  if (path == "/api/time") {
    if (!a.clock && args("epoch", v)) { long t = atol(v.c_str()); if (t > 1760000000L) a.wantTime = (uint32_t)t; }
    return done(a);
  }
  if (path == "/api/sound") {
    if (!f.number("sound", n, 0, SOUND_COUNT - 1)) return refuse("There is no such sound.");
    if (a.ringing != RING_NONE) return refuse("Stop the alarm first.");
    a.wantSound = n;
    return {200, "{}"};
  }
  if (path == "/api/update") {
    if (a.net != NET_ONLINE) return refuse("Connect the clock to your home Wi-Fi first.");
    if (a.updates.phase == UPDATE_CHECKING || a.updates.phase == UPDATE_LOADING || a.updates.phase == UPDATE_READY) return refuse("Already busy with an update.");
    a.wantInstall = args("install", v) && v == "1";
    a.wantCheck = true;
    a.updates.phase = UPDATE_CHECKING;
    return done(a);
  }
  if (path == "/api/restart") { a.restartPressed(); return {200, "{}"}; }
  if (path == "/api/erase") { a.wantErase = true; a.restartPressed(); return {200, "{}"}; }
  return {404, "{\"error\":\"Not found\"}"};
}
