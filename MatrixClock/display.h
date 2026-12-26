// Decides what the matrix shows and draws it, 30 times a second. No hardware here, so it can be previewed on a PC.
#pragma once
#include "app.h"

class Display {
 public:
  void begin(int64_t now) { bootAt = phaseAt = now; }
  void draw(App &app);          // draws into app.frame

 private:
  enum Phase : uint8_t { HELLO, BOOTING, CONNECTING, ONLINE, NO_WIFI, SETTING_TIME, RUNNING };
  enum Page  : uint8_t { PAGE_TIME, PAGE_TEMP, PAGE_WEATHER, PAGE_DATE, PAGE_TIMER, PAGE_JOIN, PAGE_COUNT };
  enum Change : uint8_t { CHANGE_SLIDE, CHANGE_WIPE, CHANGE_DISSOLVE, CHANGE_CURTAIN, CHANGE_COUNT };

  void enter(Phase p, int64_t now);
  void drawBoot(App &app, Canvas &c, uint32_t t);
  void drawRing(const App &app, Canvas &c, uint32_t t);
  void drawPage(const App &app, Canvas &c, Page p, uint32_t t);
  void drawTime(const App &app, Canvas &c);
  void drawTemp(const App &app, Canvas &c, uint32_t t);
  void drawTimer(const App &app, Canvas &c, uint32_t t);
  void drawDate(const App &app, Canvas &c, uint32_t t);
  void drawUpdate(const App &app, Canvas &c, uint32_t t);
  void drawRestart(const App &app, Canvas &c, uint32_t t);
  bool drawNote(App &app, Canvas &c);
  bool hasPage(const App &app, Page p) const;
  Page nextPage(const App &app) const;
  uint32_t pageTime(const App &app, Page p) const;
  void startChange(const Canvas &from, int64_t now);
  void applyChange(Canvas &to, int64_t now);
  std::string weatherLine(const App &app) const;

  Phase    phase = HELLO;
  int64_t  bootAt = 0, phaseAt = 0;
  Page     page = PAGE_TIME;
  int      turn = 0;                 // walks through the pages between two looks at the time
  int64_t  pageAt = 0;
  uint32_t seenPages = 0, seenNotes = 0, seenConnects = 0;

  Canvas   before;                   // the old picture while a change is running
  int64_t  changeAt = -1;
  uint8_t  change = 0;

  char     digits[4] = {' ', ' ', ' ', ' '}, oldDigits[4] = {' ', ' ', ' ', ' '};
  int64_t  digitAt[4] = {-10000, -10000, -10000, -10000};

  std::string note;
  int64_t  noteAt = -1;
};

void drawSky(Canvas &c, Sky sky, bool day, int x, int y, uint32_t t);   // the little moving weather pictures
