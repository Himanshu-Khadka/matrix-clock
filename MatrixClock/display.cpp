#include "display.h"
#include "config.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static const uint32_t SCROLL_MS = 42;      // per dot
static const uint32_t CHANGE_MS = 420;

static uint32_t scrollTime(const Font &f, const char *s) { return (textWidth(f, s) + W) * SCROLL_MS; }

static std::string upper(std::string s) {
  for (char &ch : s) ch = toupper((unsigned char)ch);
  return s;
}

// ---------- little moving pictures, 8x8 ----------

static void cloud(Canvas &c, int x, int y) {
  static const uint8_t ROWS[8] = {0b00110000, 0b01111100, 0b11111110, 0b11111111, 0b01111110, 0, 0, 0};
  c.icon(ROWS, x, y);
}

static void sun(Canvas &c, int x, int y, uint32_t t) {
  c.box(x + 2, y + 2, 4, 4);
  bool turned = t / 500 % 2;               // the rays swap between straight and slanted
  static const int8_t STRAIGHT[][2] = {{3, 0}, {4, 7}, {0, 4}, {7, 3}};
  static const int8_t SLANTED[][2] = {{0, 0}, {7, 0}, {0, 7}, {7, 7}, {1, 1}, {6, 1}, {1, 6}, {6, 6}};
  if (turned) for (auto &p : SLANTED) c.set(x + p[0], y + p[1]);
  else for (auto &p : STRAIGHT) { c.set(x + p[0], y + p[1]); c.set(x + 7 - p[0], y + p[1]); c.set(x + p[0], y + 7 - p[1]); }
}

static void moon(Canvas &c, int x, int y, uint32_t t) {
  static const uint8_t ROWS[8] = {0b00111000, 0b01110000, 0b11100000, 0b11100000, 0b11100001, 0b11110011, 0b01111110, 0b00111100};
  c.icon(ROWS, x, y);
  if (t / 700 % 3 != 0) c.set(x + 5, y + 2);
  if (t / 700 % 3 != 1) c.set(x + 7, y);
}

void drawSky(Canvas &c, Sky sky, bool day, int x, int y, uint32_t t) {
  int drift = t / 900 % 2;
  switch (sky) {
    case SKY_CLEAR:
      if (day) sun(c, x, y, t); else moon(c, x, y, t);
      break;
    case SKY_PARTLY: {
      Canvas s;
      if (day) { s.box(x + 4, y, 3, 3); if (t / 500 % 2) { s.set(x + 3, y); s.set(x + 7, y + 3); } else { s.set(x + 7, y + 1); s.set(x + 3, y + 2); } }
      else { s.set(x + 5, y); s.set(x + 4, y + 1); s.set(x + 4, y + 2); s.set(x + 5, y + 2); s.set(x + 6, y + 2); if (t / 700 % 2) s.set(x + 7, y); }
      static const uint8_t FRONT[8] = {0, 0, 0, 0b00110000, 0b01111000, 0b11111110, 0b11111111, 0};
      for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if (s.get(x + i, y + j)) c.set(x + i, y + j);
      c.box(x + 1, y + 2, 4, 1, false);
      c.icon(FRONT, x, y);
      break;
    }
    case SKY_CLOUDY: {
      static const uint8_t BACK[8] = {0, 0b00001100, 0b00011110, 0, 0, 0, 0, 0};
      c.icon(BACK, x + drift, y - 1);
      static const uint8_t FRONT[8] = {0, 0, 0, 0b00110000, 0b01111100, 0b11111110, 0b11111110, 0};
      c.icon(FRONT, x, y);
      break;
    }
    case SKY_FOG:
      for (int j = 0; j < 4; j++) {
        int shift = (int)(t / 260 + j * 3) % 10;
        for (int i = 0; i < 8; i++) if ((i + (j % 2 ? shift : 10 - shift)) % 10 > 2) c.set(x + i, y + j * 2);
      }
      break;
    case SKY_RAIN:
      cloud(c, x, y);
      for (int i = 0; i < 4; i++) {
        int fall = (int)(t / 110 + scatter(i, 1, 7) % 5) % 4;
        if (fall < 3) c.set(x + i * 2 + (i > 1), y + 5 + fall);
      }
      break;
    case SKY_SNOW:
      cloud(c, x, y - 1);
      for (int i = 0; i < 4; i++) {
        uint32_t k = t / 330 + i * 3;
        int fall = k % 5, sway = (k + i) % 2;
        if (fall < 4) c.set(x + i * 2 + sway, y + 4 + fall);
      }
      break;
    case SKY_STORM: {
      cloud(c, x, y - 1);
      uint32_t k = t % 1700;
      if (k < 130 || (k > 240 && k < 520)) {
        static const uint8_t BOLT[8] = {0, 0, 0, 0, 0b00011000, 0b00110000, 0b00011000, 0b00110000};
        c.icon(BOLT, x, y);
      }
      break;
    }
  }
}

static void face(Canvas &c, int x, int y, bool wink) {
  static const uint8_t ROWS[8] = {0b00111100, 0b01000010, 0b10100101, 0b10000001, 0b10100101, 0b10011001, 0b01000010, 0b00111100};
  c.icon(ROWS, x, y);
  if (wink) { c.set(x + 5, y + 2, false); c.set(x + 5, y + 3); c.set(x + 4, y + 3); }
}

static void waves(Canvas &c, int x, int y, int lit) {   // Wi-Fi sign, 9 wide; lit = how many arcs are on
  c.box(x + 4, y + 6, 1, 1);
  if (lit > 0) { c.set(x + 3, y + 4); c.set(x + 4, y + 4); c.set(x + 5, y + 4); }
  if (lit > 1) { c.set(x + 1, y + 3); c.box(x + 2, y + 2, 5, 1); c.set(x + 7, y + 3); }
  if (lit > 2) { c.set(x, y + 1); c.box(x + 1, y, 7, 1); c.set(x + 8, y + 1); }
}

static void bell(Canvas &c, int x, int y, uint32_t t) {
  static const uint8_t ROWS[8] = {0b00011000, 0b00111100, 0b00111100, 0b00111100, 0b00111100, 0b01111110, 0, 0};
  static const int8_t SWING[4] = {-1, 0, 1, 0};
  int swing = SWING[t / 90 % 4];
  c.icon(ROWS, x + swing, y);
  c.box(x + 3 - swing, y + 7, 2, 1);
  if (swing < 0) c.set(x + 8, y + 1);
  if (swing > 0) c.set(x, y + 1);
}

// ---------- starting up ----------

void Display::enter(Phase p, int64_t now) {
  phase = p;
  phaseAt = now;
}

void Display::drawBoot(App &app, Canvas &c, uint32_t t) {
  switch (phase) {
    case HELLO: {
      const char *s = "Hello!";
      int x = 11, col = 0;
      for (const char *p = s; *p; p++) {
        const char one[2] = {*p, 0};
        int w = textWidth(FONT_TEXT, one);
        float drop = bounce(progress(t, 250 + col * 95, 520));
        int hop = *p == '!' && t > 1500 && t < 2100 && t / 150 % 2 ? 1 : 0;
        if (t > 250u + col * 95) c.letter(FONT_TEXT, *p, x, (int)lroundf(-8 + 8 * drop) - hop);
        x += w + 1;
        col++;
      }
      Canvas f;
      face(f, 0, 0, t > 1500 && t < 1850);
      int in = (int)lroundf(-9 + 10 * easeOut(progress(t, 0, 450)));
      for (int y = 0; y < 8; y++) for (int i = 0; i < 8; i++) if (f.get(i, y)) c.set(in + i, y);
      if (t > 2300) {                                       // breaks up into dots
        float p = progress(t, 2300, 450);
        for (int y = 0; y < H; y++) for (int i = 0; i < W; i++) if (scatter(i, y, 3) % 1000 < p * 1000) c.set(i, y, false);
      }
      if (t > 2800) enter(BOOTING, app.now);
      break;
    }
    case BOOTING: {
      const char *s = "BOOTING";
      int shown = (int)(t / 90);
      int x = centered(FONT_SMALL, s);
      for (int i = 0; s[i] && i < shown; i++) x += c.letter(FONT_SMALL, s[i], x, 0) + 1;
      float p = progress(t, 250, 1500);
      p = p * p * (3 - 2 * p);
      int bar = (int)lroundf(p * W);
      c.box(0, 7, bar, 1);
      if (bar < W && t / 60 % 2) c.set(bar, 6);             // a spark at the front of the bar
      if (t > 1950) enter(app.net == NET_NONE ? RUNNING : CONNECTING, app.now);
      break;
    }
    case CONNECTING: {
      const char *s = "Connecting";
      int width = textWidth(FONT_TEXT, s) + 10;
      int off = (int)(t / SCROLL_MS) % width;
      c.text(FONT_TEXT, s, 11 - off + (t < 400 ? (int)((400 - t) / 20) : 0), 0);
      c.text(FONT_TEXT, s, 11 - off + width, 0);
      c.box(0, 0, 10, 8, false);
      waves(c, 0, 0, (int)(t / 260) % 4);
      if (t > 1500) {
        if (app.net == NET_ONLINE) enter(ONLINE, app.now);
        else if (app.net == NET_FAILED) enter(NO_WIFI, app.now);
        else if (app.net == NET_NONE) enter(RUNNING, app.now);
      }
      break;
    }
    case ONLINE: {
      static const int8_t TICK[][2] = {{0, 3}, {1, 4}, {2, 5}, {3, 4}, {4, 3}, {5, 2}, {6, 1}};
      int lit = (int)(t / 45);
      for (int i = 0; i < 7 && i < lit; i++) { c.set(TICK[i][0], TICK[i][1]); c.set(TICK[i][0], TICK[i][1] + 1); }
      if (t > 300) c.text(FONT_SMALL, "ONLINE", 9, 1);
      if (t > 1400) enter(app.clock ? RUNNING : SETTING_TIME, app.now);
      break;
    }
    case NO_WIFI:
      c.text(FONT_SMALL, "NO", 0, 1);
      waves(c, 9, 0, 3);
      if (t / 250 % 2 || t > 1200) for (int i = 0; i < 8; i++) { c.set(9 + i, i); c.set(10 + i, i, false); }
      c.text(FONT_SMALL, "WIFI", 19, 1);
      if (t > 2600) enter(RUNNING, app.now);
      break;
    case SETTING_TIME: {
      static const int8_t HAND[8][2] = {{0, -2}, {1, -1}, {2, 0}, {1, 1}, {0, 2}, {-1, 1}, {-2, 0}, {-1, -1}};
      static const uint8_t DIAL[8] = {0b00111000, 0b01000100, 0b10000010, 0b10000010, 0b10000010, 0b01000100, 0b00111000, 0};
      c.icon(DIAL, 0, 0);
      c.set(3, 3);
      auto &h = HAND[t / 110 % 8];
      c.set(3 + h[0], 3 + h[1]);
      c.set(3 + h[0] / 2, 3 + h[1] / 2);
      c.text(FONT_SMALL, "TIME", 10, 1);
      for (int i = 0; i < (int)(t / 300 % 4); i++) c.set(26 + i * 2, 5);
      if ((app.clock && t > 700) || t > 15000) enter(RUNNING, app.now);
      break;
    }
    case RUNNING: break;
  }
  if (phase == RUNNING) { page = app.clock ? PAGE_TIME : PAGE_JOIN; pageAt = app.now; turn = 0; startChange(c, app.now); }
}

// ---------- the pages ----------

void Display::drawTime(const App &app, Canvas &c) {
  struct tm t = {};
  char now[5] = "----";
  if (app.clock) {
    localtime_r(&app.clock, &t);
    int h = app.cfg.clock24 ? t.tm_hour : (t.tm_hour % 12 ? t.tm_hour % 12 : 12);
    snprintf(now, sizeof(now), app.cfg.clock24 ? "%02d%02d" : "%2d%02d", h % 100, t.tm_min % 60);
  }
  const int left = now[0] == ' ' ? -4 : 0;                 // keeps 7:05 in the middle
  const int X[4] = {1 + left, 8 + left, 18 + left, 25 + left};
  for (int i = 0; i < 4; i++) {
    if (now[i] != digits[i]) { oldDigits[i] = digits[i]; digits[i] = now[i]; digitAt[i] = app.now; }
    int64_t since = app.now - digitAt[i];
    if (since < 380) {                                     // the old digit rolls up, the new one follows it
      int up = (int)lroundf(8 * easeOut(since / 380.0f));
      c.letter(FONT_BIG, oldDigits[i], X[i], -up, 0, 6);
      c.letter(FONT_BIG, digits[i], X[i], 8 - up, 0, 6);
    } else c.letter(FONT_BIG, digits[i], X[i], 0, 0, 6);
  }
  if (!app.clock || t.tm_sec % 2 == 0) { c.box(15 + left, 1, 2, 2); c.box(15 + left, 4, 2, 2); }
  if (app.clock) c.box(t.tm_sec / 2 + 1, 7, 2, 1);         // a small runner crosses the bottom once a minute
}

void Display::drawTemp(const App &app, Canvas &c, uint32_t t) {
  drawSky(c, weatherSky(app.weather.code), app.weather.day, 0, 0, t);
  int now = shownDegrees(app.weather.tempC, app.cfg.fahrenheit);
  int shown = (int)lroundf(now * easeOut(progress(t, 0, 700)));   // counts up to the temperature
  char s[12];
  snprintf(s, sizeof(s), "%do%c", shown, app.cfg.fahrenheit ? 'F' : 'C');
  int w = textWidth(FONT_MID, s);
  c.text(FONT_MID, s, w > 22 ? W - w : 10 + (22 - w + 1) / 2, 0);
}

std::string Display::weatherLine(const App &app) const {
  bool f = app.cfg.fahrenheit;
  return std::string(weatherWords(app.weather.code)) + "   Feels like " + std::to_string(shownDegrees(app.weather.feelsC, f)) +
         "   High " + std::to_string(shownDegrees(app.weather.highC, f)) + "   Low " + std::to_string(shownDegrees(app.weather.lowC, f));
}

void Display::drawDate(const App &app, Canvas &c, uint32_t t) {
  static const char *DAY[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  struct tm d;
  localtime_r(&app.clock, &d);
  char s[12];
  snprintf(s, sizeof(s), "%s %d", DAY[d.tm_wday], d.tm_mday);
  c.text(FONT_SMALL, s, centered(FONT_SMALL, s), 0);
  int today = (d.tm_wday + 6) % 7;                         // the week along the bottom, Monday first
  for (int i = 0; i < 7; i++) {
    int x = 2 + i * 4;
    if (i == today) c.box(x, 6, 3, 2, t < 300 ? t / 60 % 2 : true);
    else c.box(x, 7, 3, 1);
  }
}

void Display::drawTimer(const App &app, Canvas &c, uint32_t t) {
  uint32_t left = app.timer.secondsLeft(app.now);
  int64_t ms = app.timer.msLeft(app.now);
  if (app.timer.state == Countdown::RUNNING && left <= 10) {   // the last ten seconds get the whole matrix
    char s[12];
    snprintf(s, sizeof(s), "%u", (unsigned)left);
    int wide = (int)strlen(s) * 7 - 1;
    int x = (W - wide) / 2;
    for (char *p = s; *p; p++) x += c.letter(FONT_BIG, *p, x, 0) + 1;
    float gone = 1 - (ms % 1000) / 1000.0f;
    int reach = (int)lroundf((W - wide) / 2.0f * (1 - gone)) - 1;    // two bars close in on each second
    if (reach > 0) { c.box(0, 1, reach, 5); c.box(W - reach, 1, reach, 5); }
    return;
  }
  char s[20];
  if (left >= 3600) snprintf(s, sizeof(s), "%u:%02u:%02u", (unsigned)(left / 3600), (unsigned)(left / 60 % 60), (unsigned)(left % 60));
  else snprintf(s, sizeof(s), "%u:%02u", (unsigned)(left / 60), (unsigned)(left % 60));
  if (app.timer.state != Countdown::PAUSED || t / 500 % 2 == 0) c.text(FONT_MID, s, centered(FONT_MID, s), 0);
  float part = app.timer.total ? ms / (app.timer.total * 1000.0f) : 0;
  c.box(0, 7, (int)ceilf(part * W), 1);
}

void Display::drawPage(const App &app, Canvas &c, Page p, uint32_t t) {
  switch (p) {
    case PAGE_TIME:    drawTime(app, c); break;
    case PAGE_TEMP:    drawTemp(app, c, t); break;
    case PAGE_WEATHER: c.text(FONT_TEXT, weatherLine(app).c_str(), W - (int)(t / SCROLL_MS), 0); break;
    case PAGE_DATE:    drawDate(app, c, t); break;
    case PAGE_TIMER:   drawTimer(app, c, t); break;
    case PAGE_JOIN:    c.text(FONT_TEXT, app.howToJoin().c_str(), W - (int)(t / SCROLL_MS), 0); break;
    case PAGE_COUNT:   break;
  }
}

bool Display::hasPage(const App &app, Page p) const {
  bool fresh = app.weather.ok && app.clock && app.clock - app.weather.readAt < WEATHER_STALE_S;
  switch (p) {
    case PAGE_TIME:    return true;
    case PAGE_TEMP:    return fresh && app.cfg.showTemp;
    case PAGE_WEATHER: return fresh && app.cfg.showWeather;
    case PAGE_DATE:    return app.clock && app.cfg.showDate;
    case PAGE_TIMER:   return app.timer.state != Countdown::IDLE;
    case PAGE_JOIN:    return !app.clock;                  // no time yet: tell people how to set it
    default:           return false;
  }
}

uint32_t Display::pageTime(const App &app, Page p) const {
  bool timing = app.timer.state == Countdown::RUNNING;
  switch (p) {
    case PAGE_TIME:    return timing ? 5000 : app.clock ? 15000 : 4000;
    case PAGE_TEMP:    return 6000;
    case PAGE_WEATHER: return scrollTime(FONT_TEXT, weatherLine(app).c_str());
    case PAGE_DATE:    return 4000;
    case PAGE_TIMER:   return 20000;
    case PAGE_JOIN:    return scrollTime(FONT_TEXT, app.howToJoin().c_str());
    default:           return 1000;
  }
}

Display::Page Display::nextPage(const App &app) const {
  for (int i = 1; i <= PAGE_COUNT; i++) {
    Page p = (Page)((page + i) % PAGE_COUNT);
    if (hasPage(app, p)) return p;
  }
  return PAGE_TIME;
}

// ---------- ringing, notes and the restart ----------

void Display::drawRing(const App &app, Canvas &c, uint32_t t) {
  if (app.ringing == RING_TIMER) {
    if (t / 420 % 2 == 0) c.text(FONT_SMALL, "TIME UP", centered(FONT_SMALL, "TIME UP"), 1);
    int r = (int)(t / 60 % 18);                            // ripples run out from the middle along both edges
    c.set(15 - r, 7); c.set(16 + r, 7); c.set(14 - r, 7); c.set(17 + r, 7);
    return;
  }
  char label[32];
  plainText(app.alarms[app.ringAlarm].label, label, sizeof(label));
  uint32_t part = 3400, scroll = label[0] ? scrollTime(FONT_TEXT, label) : 0;
  uint32_t k = t % (part + scroll);
  if (k >= part) { c.text(FONT_TEXT, label, W - (int)((k - part) / SCROLL_MS), 0); return; }
  bell(c, 0, 0, t);
  std::string s = "--:--";
  if (app.clock) { struct tm n; localtime_r(&app.clock, &n); s = app.clockText(n.tm_hour, n.tm_min, false); }
  // The time blinks off instead of lighting the whole matrix, because the amplifier needs the power right now.
  if (t % 1700 > 160) c.text(FONT_MID, s.c_str(), centered(FONT_MID, s.c_str(), 9, 23), 0);
}

bool Display::drawNote(App &app, Canvas &c) {
  if (app.noteCount != seenNotes) {
    seenNotes = app.noteCount;
    char plain[160];
    plainText(app.note.c_str(), plain, sizeof(plain));
    note = plain;
    noteAt = app.now;
  }
  if (noteAt < 0) return false;
  uint32_t t = (uint32_t)(app.now - noteAt);
  std::string small = upper(note);
  if (textWidth(FONT_SMALL, small.c_str()) <= W) {
    if (t > 1300) { noteAt = -1; return false; }
    c.text(FONT_SMALL, small.c_str(), centered(FONT_SMALL, small.c_str()), 1);
    if (note.compare(0, 5, "Light") == 0) c.box(1, 7, (app.brightness() + 1) * 30 / (MAX_BRIGHTNESS + 1), 1);
    return true;
  }
  if (t > scrollTime(FONT_TEXT, note.c_str())) { noteAt = -1; return false; }
  c.text(FONT_TEXT, note.c_str(), W - (int)(t / SCROLL_MS), 0);
  return true;
}

void Display::drawUpdate(const App &app, Canvas &c, uint32_t t) {
  c.text(FONT_SMALL, "UPDATE", centered(FONT_SMALL, "UPDATE"), 0);
  int bar = app.updates.percent * W / 100;
  c.box(0, 7, bar, 1);
  if (bar < W && t / 200 % 2) c.set(bar, 7);
}

void Display::drawRestart(const App &, Canvas &c, uint32_t t) {
  if (t < 550) { c.text(FONT_SMALL, "RESTART", centered(FONT_SMALL, "RESTART"), 1); return; }
  float p = progress(t, 550, 180);                         // like an old TV switching off
  if (p < 1) { int half = (int)lroundf(2 * (1 - p)); c.box(0, 3 - half, W, 2 + 2 * half); return; }
  int half = (int)lroundf(16 * (1 - easeOut(progress(t, 730, 220))));
  if (half > 0) c.box(16 - half, 3, half * 2, 2);
}

// ---------- changing from one picture to the next ----------

void Display::startChange(const Canvas &from, int64_t now) {
  before = from;
  changeAt = now;
  change = (change + 1) % CHANGE_COUNT;
}

void Display::applyChange(Canvas &to, int64_t now) {
  if (changeAt < 0) return;
  float p = (now - changeAt) / (float)CHANGE_MS;
  if (p >= 1) { changeAt = -1; return; }
  float e = easeOut(p);
  Canvas out;
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    bool on = false;
    switch (change) {
      case CHANGE_SLIDE: { int up = (int)lroundf(e * 9); on = y + up < H ? before.get(x, y + up) : to.get(x, y + up - 9); break; }
      case CHANGE_WIPE:  { int edge = (int)lroundf(p * (W + 2)) - 1; on = x == edge ? true : x < edge ? to.get(x, y) : before.get(x, y); break; }
      case CHANGE_DISSOLVE: on = scatter(x, y, 11) % 1000 < p * 1000 ? to.get(x, y) : before.get(x, y); break;
      default: { int open = (int)lroundf(e * 17); int from = x < 16 ? 15 - x : x - 16; on = from == open ? true : from < open ? to.get(x, y) : before.get(x, y); }
    }
    out.set(x, y, on);
  }
  to = out;
}

// ---------- one picture ----------

void Display::draw(App &app) {
  Canvas c;
  const int64_t now = app.now;

  if (app.restartAt) {
    drawRestart(app, c, (uint32_t)(now - app.restartAt));
    app.frame = c;
    return;
  }
  if (app.ringing != RING_NONE && phase != HELLO) {
    drawRing(app, c, (uint32_t)(now - app.ringSince));
    app.frame = c;
    return;
  }
  if (app.connectCount != seenConnects) {                  // new Wi-Fi details came in from the page
    seenConnects = app.connectCount;
    if (phase == RUNNING) { enter(CONNECTING, now); changeAt = -1; }
  }
  if (phase != RUNNING) {
    drawBoot(app, c, (uint32_t)(now - phaseAt));
    app.frame = c;
    if (phase != RUNNING) return;
    c.clear();
  }
  if (app.updates.phase == UPDATE_LOADING || app.updates.phase == UPDATE_READY) {
    drawUpdate(app, c, (uint32_t)now);
    app.frame = c;
    pageAt = now;
    return;
  }
  if (drawNote(app, c)) { app.frame = c; pageAt = now; return; }

  bool skip = app.pageCount != seenPages;
  seenPages = app.pageCount;
  uint32_t shown = (uint32_t)(now - pageAt);
  bool lastSeconds = app.timer.state == Countdown::RUNNING && app.timer.secondsLeft(now) <= 10;
  Page want = page;
  if (lastSeconds) want = PAGE_TIMER;
  else if (!hasPage(app, page)) want = PAGE_TIME;
  else if (skip) want = nextPage(app);
  else if (shown >= pageTime(app, page)) {
    if (page == PAGE_TIME) {                               // time, one other page, time, the next other page...
      Page rest = page;
      for (int i = 0; i < PAGE_COUNT; i++) {
        turn = (turn + 1) % PAGE_COUNT;
        if (turn != PAGE_TIME && hasPage(app, (Page)turn)) { rest = (Page)turn; break; }
      }
      if (app.timer.state != Countdown::IDLE) rest = PAGE_TIMER;
      want = rest;
    } else want = PAGE_TIME;
    if (want == page) pageAt = now;
  }
  if (want != page) {
    startChange(app.frame, now);
    page = want;
    pageAt = now;
    shown = 0;
  }
  drawPage(app, c, page, (uint32_t)(now - pageAt));
  applyChange(c, now);
  app.frame = c;
}
