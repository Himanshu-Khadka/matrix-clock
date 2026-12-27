// PC tests for everything that doesn't need the board. Run: test/run.sh
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <Preferences.h>
#include "../MatrixClock/api.h"
#include "../MatrixClock/config.h"
#include "../MatrixClock/display.h"
#include "../MatrixClock/json.h"
#include "../MatrixClock/storage.h"
#include "../MatrixClock/synth.h"
#include "../MatrixClock/version.h"

static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); fails++; } } while (0)

static const char *EDMONTON = "CST6", *NEW_YORK = "EST5EDT,M3.2.0,M11.1.0", *NEPAL = "<+0545>-5:45", *SYDNEY = "AEST-10AEDT,M10.1.0,M4.1.0/3";
static void zone(const char *z) { setenv("TZ", z, 1); tzset(); }
static time_t at(int y, int mo, int d, int h, int mi, int s = 0) { struct tm t = {}; t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = s; t.tm_isdst = -1; return mktime(&t); }
static Alarm alarm(int h, int m, int days = 0) { Alarm a; memset(&a, 0, sizeof a); a.used = a.on = true; a.hour = h; a.minute = m; a.days = days; return a; }
static int count(time_t from, time_t to, int step, Alarm *a, int n) { AlarmWatch w; int c = 0; for (time_t t = from; t <= to; t += step) for (uint16_t d = w.check(t, a, n); d; d &= d - 1) c++; return c; }

static void alarms() {
  zone(EDMONTON);
  { Alarm a = alarm(7, 0); AlarmWatch w; int c = 0; time_t rang = 0;
    for (time_t t = at(2026, 12, 28, 6, 58); t < at(2026, 12, 30, 8, 0); t++) for (int k = 0; k < 3; k++) if (w.check(t, &a, 1)) { c++; rang = t; }
    CHECK(c == 1); CHECK(rang == at(2026, 12, 28, 7, 0)); CHECK(!a.on); }
  { Alarm a = alarm(7, 0, 62); CHECK(count(at(2026, 12, 26, 0, 0), at(2027, 1, 1, 23, 59), 20, &a, 1) == 5); CHECK(a.on); }        // Sat..Fri: 5 weekdays
  { Alarm a = alarm(7, 0, 65); CHECK(count(at(2026, 12, 26, 0, 0), at(2027, 1, 1, 23, 59), 20, &a, 1) == 2); }
  { Alarm a = alarm(0, 0, 127); CHECK(count(at(2026, 12, 31, 23, 50), at(2027, 1, 2, 0, 10), 1, &a, 1) == 2); }                    // midnight, new year
  { Alarm a = alarm(23, 59, 127); CHECK(count(at(2028, 2, 28, 12, 0), at(2028, 3, 1, 23, 59, 30), 10, &a, 1) == 3); }               // leap day
  { Alarm a = alarm(7, 0); a.on = false; CHECK(count(at(2026, 12, 28, 6, 0), at(2026, 12, 28, 8, 0), 20, &a, 1) == 0); }
  { Alarm a[3] = {alarm(7, 0), alarm(7, 0, 127), alarm(7, 1)}; AlarmWatch w; w.check(at(2026, 12, 28, 6, 59), a, 3); CHECK(w.check(at(2026, 12, 28, 7, 0), a, 3) == 3); CHECK(w.check(at(2026, 12, 28, 7, 1), a, 3) == 4); }
  { Alarm a = alarm(7, 0); AlarmWatch w; w.check(at(2026, 12, 28, 6, 58, 50), &a, 1); CHECK(w.check(at(2026, 12, 28, 7, 2), &a, 1) == 1); }     // the clock jumped over it
  { Alarm a = alarm(7, 0); AlarmWatch w; w.check(at(2026, 12, 28, 6, 30), &a, 1); CHECK(w.check(at(2026, 12, 28, 7, 30), &a, 1) == 0); }       // far too late: no
  { Alarm a = alarm(7, 0, 127); AlarmWatch w; w.check(at(2026, 12, 28, 6, 59), &a, 1); CHECK(w.check(at(2026, 12, 28, 7, 0), &a, 1)); w.check(at(2026, 12, 28, 6, 59), &a, 1); CHECK(!w.check(at(2026, 12, 28, 7, 0, 5), &a, 1)); }   // stepped back
  { Alarm a = alarm(7, 0, 127); AlarmWatch w; CHECK(w.check(at(2026, 12, 28, 7, 0, 30), &a, 1) == 1); }                             // powered on inside the minute

  // Alberta stays on UTC-6: 7:00 is 13:00 UTC in winter and in summer.
  CHECK(at(2027, 1, 15, 7, 0) % 86400 == 13 * 3600); CHECK(at(2027, 7, 15, 7, 0) % 86400 == 13 * 3600);

  // Places that do change their clocks: once a day, every day, whatever the hour.
  for (const char *z : {NEW_YORK, SYDNEY, NEPAL}) {
    zone(z);
    Alarm a[6] = {alarm(1, 30, 127), alarm(2, 30, 127), alarm(3, 0, 127), alarm(2, 0, 127), alarm(12, 0, 127), alarm(0, 0, 127)};
    AlarmWatch w; int c[6] = {0};
    for (time_t t = at(2027, 1, 1, 0, 0) - 30; t < at(2028, 1, 1, 0, 0) - 30; t += 30) { uint16_t d = w.check(t, a, 6); for (int i = 0; i < 6; i++) c[i] += d >> i & 1; }
    for (int i = 0; i < 6; i++) CHECK(c[i] == 365);
  }

  zone(EDMONTON);
  { Alarm a[4] = {alarm(7, 0, 62), alarm(9, 30, 65), alarm(6, 0), alarm(5, 0)}; a[3].on = false; int i = -1;
    CHECK(nextAlarm(at(2026, 12, 26, 1, 0), a, 4, &i) == at(2026, 12, 26, 6, 0)); CHECK(i == 2);
    a[2].on = false; CHECK(nextAlarm(at(2026, 12, 26, 9, 30), a, 4, &i) == at(2026, 12, 27, 9, 30)); CHECK(i == 1);
    CHECK(nextAlarm(at(2026, 12, 27, 10, 0), a, 4, &i) == at(2026, 12, 28, 7, 0)); CHECK(i == 0);
    Alarm weekly = alarm(8, 0, 1); CHECK(nextAlarm(at(2026, 12, 27, 8, 0), &weekly, 1, &i) == at(2027, 1, 3, 8, 0));                 // the same weekday, a week on
    a[0].on = a[1].on = false; CHECK(nextAlarm(at(2026, 12, 26, 1, 0), a, 4, &i) == 0); }
  CHECK(inNight(23 * 60, 1320, 420)); CHECK(inNight(0, 1320, 420)); CHECK(!inNight(420, 1320, 420)); CHECK(!inNight(720, 1320, 420)); CHECK(inNight(120, 60, 300)); CHECK(!inNight(60, 60, 60));
}

static void timer() {
  Countdown t;
  t.start(90, 1000); CHECK(t.secondsLeft(1000) == 90); CHECK(t.secondsLeft(1001) == 90); CHECK(t.secondsLeft(2000) == 89); CHECK(!t.done(90999)); CHECK(t.done(91000));
  t.pause(31000); CHECK(t.secondsLeft(999999) == 60); CHECK(!t.done(999999)); t.resume(500000); CHECK(t.done(560000)); CHECK(!t.done(559999));
  t.add(60, 500000); CHECK(t.secondsLeft(500000) == 120); CHECK(t.total == 120);
  t.start(999999, 0); CHECK(t.secondsLeft(0) == MAX_TIMER_S); t.add(100, 0); CHECK(t.secondsLeft(0) == MAX_TIMER_S);
  t.cancel(); CHECK(t.secondsLeft(5) == 0); CHECK(!t.done(1 << 30));
}

static void keys() {
  Key k(30, 700); uint32_t t = 0xFFFFFF00u;   // starts just before the millisecond counter wraps round to 0
  auto run = [&](bool down, int ms) { int seen = 0; for (int i = 0; i < ms; i += 5) { Press p = k.update(down, t += 5); if (p != PRESS_NONE) seen = seen * 10 + p; } return seen; };
  CHECK(run(true, 200) == 0); CHECK(!k.isDown());          // held at power on: ignored
  CHECK(run(false, 200) == 0);
  CHECK(run(true, 200) == 0); CHECK(k.isDown()); CHECK(run(false, 100) == PRESS_TAP);
  CHECK(run(true, 1500) == PRESS_HOLD); CHECK(run(false, 100) == 0);
  for (int i = 0; i < 20; i++) CHECK(run(i & 1, 10) == 0);  // contact bounce
  CHECK(run(false, 100) == 0);
}

struct Board {   // the parts of MatrixClock.ino that matter here: load, tick, save
  App a; Display d; int64_t ms = 0; time_t t;
  Board(time_t start, bool byButton = false, bool known = true) : t(start) { Running r; storageLoad(a, r); if (!a.cfg.apName[0]) { copyText(a.cfg.apName, 33, "MatrixClock-TEST"); copyText(a.cfg.apPass, 65, "abcdefgh"); } a.begin(r, byButton, 0); d.begin(0); timeKnown = known; step(0); }
  bool timeKnown;
  void step(int64_t by) { ms += by; a.tick(ms, timeKnown ? t + ms / 1000 : 0); d.draw(a); if (a.dirty) { storageSave(a, a.dirty); a.dirty = 0; } }
  void run(int seconds) { for (int i = 0; i < seconds * 4; i++) step(250); }
  Reply post(const char *path, std::initializer_list<std::pair<const char *, std::string>> f, bool page = true) {
    return apiHandle(a, true, path, [&](const char *n, std::string &v) { for (auto &p : f) if (!strcmp(p.first, n)) { v = p.second; return true; } return false; }, page);
  }
  std::string state() { return apiHandle(a, false, "/api/state", [](const char *, std::string &) { return false; }, false).body; }
};

static void restarts() {
  const time_t T = at(2026, 12, 28, 6, 50);
  Preferences::flash().clear();
  { Board b(T);
    CHECK(b.post("/api/settings", {{"clock24", "1"}, {"brightness", "7"}, {"nightFrom", "1290"}, {"volume", "35"}, {"place", "Montréal"}, {"lat", "45.5088"}, {"lon", "-73.5878"}, {"zone", "EST5EDT,M3.2.0,M11.1.0"}, {"zoneName", "America/Toronto"}}).status == 200);
    CHECK(b.post("/api/settings", {{"zone", "CST6"}, {"zoneName", "America/Edmonton"}}).status == 200);
    CHECK(b.post("/api/wifi", {{"name", "Home \"2\""}, {"pass", "p@ss w0rd"}}).status == 200);
    CHECK(b.post("/api/alarm", {{"hour", "7"}, {"minute", "0"}, {"days", "62"}, {"label", "Gym"}, {"sound", "3"}}).status == 200);
    CHECK(b.post("/api/timer", {{"do", "start"}, {"seconds", "1500"}}).status == 200);
    b.run(60); }
  // power cut for a minute; the time only becomes known 5 seconds after start
  { Board b(T + 120, false, false);
    CHECK(b.a.cfg.clock24); CHECK(b.a.cfg.brightness == 7); CHECK(b.a.cfg.nightFrom == 1290); CHECK(b.a.cfg.volume == 35); CHECK(!strcmp(b.a.cfg.place, "Montréal")); CHECK(fabsf(b.a.cfg.lon + 73.5878f) < 1e-3f);
    CHECK(!strcmp(b.a.cfg.wifiSsid, "Home \"2\"")); CHECK(!strcmp(b.a.cfg.wifiPass, "p@ss w0rd")); CHECK(!strcmp(b.a.cfg.zone, "CST6"));
    CHECK(b.a.alarms[0].used && b.a.alarms[0].hour == 7 && b.a.alarms[0].days == 62 && b.a.alarms[0].sound == 3 && !strcmp(b.a.alarms[0].label, "Gym"));
    b.run(5); CHECK(b.a.timer.state == Countdown::IDLE);
    b.timeKnown = true; b.step(250); CHECK(b.a.timer.state == Countdown::RUNNING); CHECK(abs((int)b.a.timer.secondsLeft(b.ms) - (1500 - 125)) <= 2);
    b.post("/api/timer", {{"do", "pause"}}); b.run(1); }
  { Board b(T + 400); CHECK(b.a.timer.state == Countdown::PAUSED); CHECK(abs((int)b.a.timer.secondsLeft(0) - 1375) <= 3);
    b.post("/api/timer", {{"do", "start"}, {"seconds", "60"}}); b.run(1); }
  { Board b(T + 500); CHECK(b.a.ringing == RING_TIMER); b.a.touch(0, PRESS_TAP); CHECK(b.a.ringing == RING_NONE); CHECK(!b.a.snoozeAt); b.run(1); }   // it ran out while the power was off
  { Board b(T + 590); CHECK(b.a.ringing == RING_NONE); b.run(15); CHECK(b.a.ringing == RING_ALARM); }                    // 7:00 rings
  { Board b(T + 630); CHECK(b.a.ringing == RING_ALARM);                                                                  // power dip: rings on
    b.a.touch(1, PRESS_TAP); CHECK(b.a.ringing == RING_NONE); b.run(299); CHECK(b.a.ringing == RING_NONE); b.run(3); CHECK(b.a.ringing == RING_ALARM); }
  { Board b(T + 950, true); CHECK(b.a.ringing == RING_NONE); b.run(5); CHECK(b.a.ringing == RING_NONE); }                // the restart button silences it
  { Board b(T + 86400 + 590); b.run(12); CHECK(b.a.ringing == RING_ALARM); b.a.touch(2, PRESS_HOLD); CHECK(b.a.ringing == RING_NONE && !b.a.snoozeAt);
    b.a.alarms[0].minute = 5; b.run(300); CHECK(b.a.ringing == RING_ALARM); b.run(601); CHECK(b.a.ringing == RING_NONE); }  // stops by itself after ten minutes
  { Board b(T + 86400 * 20); CHECK(b.a.ringing == RING_NONE); CHECK(b.a.timer.state == Countdown::IDLE); }                // switched on weeks later: quiet
  { int before = Preferences::writes(); Board b(T + 86400 * 21 + 8 * 3600); b.run(1800); CHECK(Preferences::writes() == before); }   // doesn't wear the flash out by itself
}

static void page() {
  Preferences::flash().clear();
  Board b(at(2026, 12, 28, 6, 50));
  CHECK(b.post("/api/alarm", {{"hour", "7"}, {"minute", "0"}}, false).status == 403);
  CHECK(b.post("/api/alarm", {{"minute", "0"}}).status == 400);
  for (int i = 0; i < MAX_ALARMS; i++) CHECK(b.post("/api/alarm", {{"id", "-1"}, {"hour", "8"}, {"minute", std::to_string(i)}}).status == 200);
  CHECK(b.post("/api/alarm", {{"hour", "9"}, {"minute", "0"}}).status == 400);
  CHECK(b.post("/api/alarm", {{"id", "3"}, {"on", "0"}}).status == 200); CHECK(!b.a.alarms[3].on && b.a.alarms[3].hour == 8 && b.a.alarms[3].minute == 3);
  CHECK(b.post("/api/alarm/delete", {{"id", "3"}}).status == 200); CHECK(!b.a.alarms[3].used);
  CHECK(b.post("/api/alarm", {{"hour", "6"}, {"minute", "50"}}).status == 200); b.run(5); CHECK(b.a.ringing == RING_NONE);   // set for this minute: tomorrow
  CHECK(b.post("/api/alarm", {{"hour", "99"}, {"id", "3"}, {"minute", "-4"}, {"label", "ééééééééééééééééééé\"<b>"}}).status == 200);
  CHECK(b.a.alarms[3].hour == 23 && b.a.alarms[3].minute == 0); CHECK(strlen(b.a.alarms[3].label) == 24);
  CHECK(b.post("/api/wifi", {{"name", ""}}).status == 400); CHECK(b.post("/api/wifi", {{"name", "x"}, {"pass", "short"}}).status == 400);
  CHECK(b.post("/api/settings", {{"zone", "$(rm)"}}).status == 400); CHECK(b.post("/api/ap", {{"name", "Clock"}, {"pass", "1234567"}}).status == 400);
  CHECK(b.post("/api/timer", {{"do", "start"}, {"seconds", "0"}}).status == 400); CHECK(b.post("/api/nothing", {}).status == 404);
  CHECK(b.post("/api/settings", {{"brightness", "15"}, {"volume", "900"}, {"snoozeMinutes", "0"}}).status == 200); CHECK(b.a.cfg.brightness == MAX_BRIGHTNESS && b.a.cfg.volume == 100 && b.a.cfg.snoozeMinutes == 1);
  std::string s = b.state(); CHECK(s.find("p@ss") == std::string::npos); CHECK(s.find("wifiPass") == std::string::npos);
  double n; char name[40]; CHECK(jsonNumber(jsonFind(s.c_str(), "maxAlarms"), n) && n == MAX_ALARMS); CHECK(jsonText(jsonFind(jsonFind(s.c_str(), "cfg"), "place"), name, 40) && !strcmp(name, "Edmonton"));
}

static void updates() {
  Release r;
  const std::string HASH(64, 'a');
  // Shaped like GitHub's own answer: other files first, and a "size" and a "name" that belong to something else.
  const std::string g = "{\"url\":\"x\",\"author\":{\"login\":\"bot\",\"id\":1},\"tag_name\":\"v1.3.12\",\"name\":\"v1.3.12\",\"draft\":false,\"assets\":["
    "{\"id\":1,\"name\":\"MatrixClock-factory.bin\",\"uploader\":{\"name\":\"MatrixClock.bin\",\"size\":5},\"size\":1530512,\"digest\":\"sha256:" + std::string(64, 'b') + "\"},"
    "{\"id\":2,\"name\":\"MatrixClock.bin\",\"label\":\"\",\"size\":1464960,\"digest\":\"sha256:" + HASH + "\",\"download_count\":0},"
    "{\"id\":3,\"name\":\"version.json\",\"size\":90,\"digest\":null}],\"body\":\"Notes with \\\"quotes\\\" and ]}\"}";
  const char *GOOD = g.c_str();
  CHECK(releaseParse(GOOD, r) && r.build == 12 && r.size == 1464960 && !strcmp(r.tag, "v1.3.12") && HASH == r.sha256);
  CHECK(firmwareUrl(r) == "https://github.com/Himanshu-Khadka/matrix-clock/releases/download/v1.3.12/MatrixClock.bin");
  auto with = [&](const std::string &a, const std::string &b) { std::string s = g; size_t i = s.find(a); CHECK(i != std::string::npos); s.replace(i, a.size(), b); Release x; return releaseParse(s.c_str(), x); };
  CHECK(!with("\"v1.3.12\"", "\"../../evil.3\"")); CHECK(!with("v1.3.12", "")); CHECK(!with("v1.3.12", "v1.3.")); CHECK(!with("v1.3.12", "latest")); CHECK(!with("v1.3.12", "v1.3.0")); CHECK(!with("v1.3.12", "v1.3.12a"));
  CHECK(!with("1464960", "99999999")); CHECK(!with("1464960", "0")); CHECK(!with("\"sha256:" + HASH + "\"", "null")); CHECK(!with("sha256:" + HASH, "sha256:" + HASH.substr(1))); CHECK(!with("sha256:" + HASH, "sha512:" + HASH)); CHECK(!with(HASH, "z" + HASH.substr(1)));
  CHECK(!with("\"id\":2,\"name\":\"MatrixClock.bin\"", "\"id\":2,\"name\":\"Other.bin\""));
  const size_t enough = g.find(HASH) + 64;
  for (size_t i = 0; i < g.size(); i++) { Release x; bool ok = releaseParse(g.substr(0, i).c_str(), x); CHECK(!ok || i >= enough); CHECK(ok == (x.build != 0)); }
  CHECK(!releaseParse("Not Found", r)); CHECK(r.build == 12);

  Preferences::flash().clear();
  Board b(at(2026, 12, 28, 6, 0)); b.a.net = NET_ONLINE; b.run(5);
  CHECK(!b.a.newVersion() && !b.a.mayInstall());
  releaseParse(GOOD, b.a.updates.latest); CHECK(b.a.newVersion());
  CHECK(b.a.mayInstall() == (FW_BUILD > 0));               // a computer-made build waits to be asked
  CHECK(b.a.goodMoment());
  b.post("/api/alarm", {{"hour", "6"}, {"minute", "9"}}); CHECK(!b.a.goodMoment());                       // alarm in 9 minutes
  b.post("/api/alarm", {{"id", "0"}, {"hour", "6"}, {"minute", "12"}}); CHECK(b.a.goodMoment());
  b.a.wantInstall = true; CHECK(b.a.mayInstall()); b.a.wantInstall = false;
  b.post("/api/timer", {{"do", "start"}, {"seconds", "5"}}); CHECK(!b.a.goodMoment()); b.run(6); CHECK(b.a.ringing == RING_TIMER); b.a.wantInstall = true; CHECK(!b.a.goodMoment() && !b.a.mayInstall()); b.a.wantInstall = false; b.a.stopRinging();
  CHECK(b.a.goodMoment()); b.run(720); CHECK(b.a.ringing == RING_ALARM); b.a.snooze(); CHECK(!b.a.goodMoment()); b.a.stopRinging(); CHECK(b.a.goodMoment());
  CHECK(b.post("/api/update", {{"install", "1"}}, false).status == 403); CHECK(!b.a.wantCheck);
  CHECK(b.post("/api/update", {{"install", "1"}}).status == 200); CHECK(b.a.wantCheck && b.a.wantInstall); CHECK(b.post("/api/update", {}).status == 400);
  b.a.updates.phase = UPDATE_LOADING; b.a.updates.percent = 50; b.step(33); int lit = 0; for (int x = 0; x < 32; x++) lit += b.a.frame.get(x, 7); CHECK(lit == 16 || lit == 17);
  b.a.ring(RING_ALARM, 0); b.step(3400 - 33); CHECK(b.a.frame.row[7] != 0xFFFF0000u);                      // an alarm still shows during a download
  b.a.net = NET_FAILED; b.a.updates.phase = UPDATE_IDLE; CHECK(b.post("/api/update", {}).status == 400);
  b.post("/api/settings", {{"autoUpdate", "0"}}); b.run(1); Board c(at(2026, 12, 28, 8, 0)); CHECK(!c.a.cfg.autoUpdate);
}

static void soundReport() {
  Preferences::flash().clear();
  Board b(at(2026, 12, 28, 6, 0));
  auto has = [&](const char *t) { return b.state().find(t) != std::string::npos; };
  CHECK(has("\"sound\":{\"count\":0,\"ok\":true,\"text\":\"\"}"));
  b.a.soundCheck = 0x100; CHECK(has("\"count\":1,\"ok\":true")); CHECK(has("leaving the clock's board")); CHECK(!has("Stuck"));
  b.a.soundCheck = 0x200 | SOUND_LRC_STUCK; CHECK(has("\"count\":2,\"ok\":false")); CHECK(has("Stuck: LRC (GPIO 20). Look")); CHECK(!has("BCLK (GPIO"));
  b.a.soundCheck = 0x300 | SOUND_BCLK_STUCK | SOUND_DIN_STUCK; CHECK(has("Stuck: BCLK (GPIO 7), DIN (GPIO 5). Look"));
  b.a.soundCheck = 0x400 | SOUND_NO_FLOW; CHECK(has("audio output stopped"));
  b.a.soundCheck = 0x500 | SOUND_NO_START; CHECK(has("couldn't start its audio output"));
}

static void touches() {
  Preferences::flash().clear();
  Board b(at(2026, 12, 28, 12, 0)); b.a.net = NET_NONE; b.run(8);
  b.a.touch(1, PRESS_TAP); CHECK(b.a.timer.state == Countdown::RUNNING && b.a.timer.total == 300); b.a.touch(1, PRESS_TAP); CHECK(b.a.timer.state == Countdown::PAUSED); b.a.touch(1, PRESS_TAP); CHECK(b.a.timer.state == Countdown::RUNNING);
  b.a.touch(1, PRESS_HOLD); CHECK(b.a.timer.state == Countdown::IDLE);
  int was = b.a.cfg.brightness; b.a.touch(2, PRESS_TAP); CHECK(b.a.cfg.brightness == was + 1);
  for (int i = 0; i < 20; i++) { b.a.touch(2, PRESS_TAP); CHECK(b.a.cfg.brightness <= MAX_BRIGHTNESS); }
  b.a.cfg.swapTouch = true; b.a.touch(0, PRESS_HOLD); CHECK(b.a.note == "No alarm"); b.a.touch(2, PRESS_HOLD); CHECK(b.a.note.find(b.a.cfg.apPass) != std::string::npos);
  Board n(at(2026, 12, 28, 23, 0)); CHECK(n.a.brightness() == n.a.cfg.nightBrightness); int day = n.a.cfg.brightness; n.a.touch(2, PRESS_TAP); CHECK(n.a.cfg.brightness == day && n.a.cfg.nightBrightness == 1);   // at night only the night level moves
  b.a.restartPressed(); CHECK(b.a.restartAt); b.a.touch(1, PRESS_TAP); CHECK(b.a.timer.state == Countdown::IDLE);
}

static void weather() {
  Weather w;
  const char *REPLY = "{\"latitude\":53.54,\"timezone\":\"America/Edmonton\",\"current_units\":{\"time\":\"iso8601\",\"temperature_2m\":\"°C\",\"weather_code\":\"wmo code\"},"
    "\"current\":{\"time\":\"2026-12-26T00:45\",\"interval\":900,\"temperature_2m\":-12.4,\"apparent_temperature\":-18.0,\"weather_code\":71,\"is_day\":0},"
    "\"daily_units\":{\"temperature_2m_max\":\"°C\"},\"daily\":{\"time\":[\"2026-12-26\"],\"temperature_2m_max\":[-8.2],\"temperature_2m_min\":[-15.9]}}";
  CHECK(weatherParse(REPLY, w)); CHECK(fabsf(w.tempC + 12.4f) < .01f && fabsf(w.lowC + 15.9f) < .01f && w.code == 71 && !w.day);
  std::string whole = REPLY;
  for (size_t i = 0; i < whole.size(); i++) { Weather x; weatherParse(whole.substr(0, i).c_str(), x); placesParse(whole.substr(0, i).c_str()); }   // cut off anywhere: no crash
  CHECK(!weatherParse("{\"error\":true}", w)); CHECK(!weatherParse("", w)); CHECK(!weatherParse("<html>", w)); CHECK(!weatherParse("{\"current\":{\"temperature_2m\":null,\"weather_code\":1}}", w));
  CHECK(shownDegrees(-0.4f, false) == 0); CHECK(shownDegrees(-40, true) == -40); CHECK(shownDegrees(-12.4f, false) == -12);
  for (int c : {0, 1, 2, 3, 45, 48, 51, 53, 55, 56, 57, 61, 63, 65, 66, 67, 71, 73, 75, 77, 80, 81, 82, 85, 86, 95, 96, 97, 99}) CHECK(strcmp(weatherWords(c), "Weather"));
  CHECK(weatherSky(71) == SKY_SNOW && weatherSky(80) == SKY_RAIN && weatherSky(95) == SKY_STORM && weatherSky(0) == SKY_CLEAR);
  std::string p = placesParse("{\"results\":[{\"name\":\"Montr\\u00e9al\",\"latitude\":45.5,\"longitude\":-73.5,\"admin1\":\"Quebec\",\"country\":\"Canada\",\"timezone\":\"America/Toronto\",\"postcodes\":[\"a]\",\"}\"]},{\"name\":\"X\\\"Y\",\"latitude\":1,\"longitude\":2}]}");
  CHECK(p.find("Montréal") != std::string::npos); CHECK(p.find("X\\\"Y") != std::string::npos); CHECK(placesParse("{\"generationtime_ms\":0.5}") == "[]");
  CHECK(placesUrl("São P&=").find("S%C3%A3o%20P%26%3D") != std::string::npos);
  char t[20]; plainText("Zoë’s café", t, sizeof t); CHECK(!strcmp(t, "Zoes cafe"));
}

static void sounds() {
  const std::set<int> AMP_RATES = {8000, 16000, 32000, 44100, 48000, 88200, 96000};   // from the MAX98357A datasheet
  CHECK(AMP_RATES.count(SOUND_RATE));
  for (int s = 0; s < SOUND_COUNT; s++) for (int volume : {0, 60, 100}) {
    Synth y; y.start(s, volume, true); int peak = 0, jump = 0, last = 0; double sum = 0; int16_t buf[256];
    const int N = SOUND_RATE * 25 / 256;
    for (int i = 0; i < N; i++) { y.render(buf, 256); for (int v : buf) { peak = std::max(peak, abs(v)); jump = std::max(jump, abs(v - last)); last = v; sum += v; } }
    CHECK(peak <= 32767 * MAX_LOUDNESS + 2); CHECK(volume ? peak > 1000 : peak == 0); CHECK(fabs(sum / N / 256) < 30); CHECK(jump <= peak * 1.1 + 1); CHECK(y.active());
    y.start(s, volume, false); for (int i = 0; i < SOUND_RATE * 6 / 256; i++) y.render(buf, 256); CHECK(!y.active()); CHECK(buf[255] == 0);
  }
}

static void pictures() {   // a long run through everything the matrix can show: it must never go blank for long or crash
  Preferences::flash().clear();
  Board b(at(2026, 12, 28, 9, 58), false, false); b.a.net = NET_CONNECTING;
  int dark = 0, worst = 0; std::set<std::string> seen;
  srand(4);
  for (int i = 0; i < 90000; i++) {
    b.step(33);
    if (i == 120) { b.a.net = NET_ONLINE; } if (i == 200) b.timeKnown = true;
    if (i % 400 == 0) { static const int C[] = {0, 2, 3, 45, 61, 73, 95, 99}; b.a.weather = Weather(); b.a.weather.ok = true; b.a.weather.code = C[rand() % 8]; b.a.weather.tempC = rand() % 90 - 50; b.a.weather.day = rand() % 2; b.a.weather.readAt = b.a.clock; b.a.cfg.fahrenheit = rand() % 2; b.a.cfg.showDate = rand() % 2; b.a.cfg.clock24 = rand() % 2; }
    if (i > 300 && rand() % 90 == 0) b.a.touch(rand() % 3, rand() % 4 ? PRESS_TAP : PRESS_HOLD);
    if (rand() % 3000 == 0) b.post("/api/alarm", {{"id", "0"}, {"hour", std::to_string(localMinute(b.a.clock + 60) / 60 % 24)}, {"minute", std::to_string(localMinute(b.a.clock + 60) % 60)}, {"on", "1"}, {"label", "Zoë"}});
    if (rand() % 2500 == 0) b.post("/api/timer", {{"do", "start"}, {"seconds", std::to_string(rand() % 12 + 1)}});
    uint32_t any = 0; for (uint32_t r : b.a.frame.row) any |= r;
    dark = any ? 0 : dark + 1; worst = std::max(worst, dark);
  }
  CHECK(worst * 33 < 1000);
}

int main() {
  alarms(); timer(); keys(); zone(EDMONTON); restarts(); page(); updates(); soundReport(); touches(); weather(); sounds(); pictures();
  if (fails) printf("%d of %d checks failed\n", fails, checks); else printf("all %d checks passed\n", checks);
  return fails != 0;
}
