// Alarms and the countdown timer. Pure logic, so it is tested on a PC (see test/).
#pragma once
#include <stdint.h>
#include <time.h>

static const int MAX_ALARMS = 10;
static const uint32_t MAX_TIMER_S = 9 * 3600 + 59 * 60 + 59;   // 9:59:59 is the longest that fits the matrix

struct Alarm {
  bool     used;
  bool     on;
  uint8_t  hour, minute;
  uint8_t  days;        // bit 0 = Sunday ... bit 6 = Saturday; 0 = once, then it switches itself off
  uint8_t  sound;
  char     label[25];
  uint32_t lastFired;   // local minute it last rang in, so one minute never rings twice
};

// Finds the alarms that are due. Call it often with the current time.
// It copes with missed minutes, small clock corrections and daylight saving changes.
class AlarmWatch {
 public:
  uint16_t check(time_t now, Alarm *alarms, int count);   // returns one bit per alarm that is due
  void     forget() { lastMinute = 0; }                   // call after the time zone changes
 private:
  int64_t  lastMinute = 0;
  uint32_t lastLocal = 0;
};

uint32_t localMinute(time_t t);   // minutes since 1970 on the local clock
time_t   nextAlarm(time_t now, const Alarm *alarms, int count, int *which);   // 0 when none is set
bool     inNight(int minuteOfDay, int from, int to);     // the night may run past midnight

struct Countdown {
  enum State : uint8_t { IDLE, RUNNING, PAUSED };
  State    state = IDLE;
  uint32_t total = 0;      // seconds it was started with
  int64_t  endMs = 0;      // while running
  int64_t  leftMs = 0;     // while paused

  void     start(uint32_t seconds, int64_t nowMs);
  void     pause(int64_t nowMs);
  void     resume(int64_t nowMs);
  void     add(uint32_t seconds, int64_t nowMs);
  void     cancel() { state = IDLE; }
  int64_t  msLeft(int64_t nowMs) const;
  uint32_t secondsLeft(int64_t nowMs) const { return (uint32_t)((msLeft(nowMs) + 999) / 1000); }
  bool     done(int64_t nowMs) const { return state == RUNNING && nowMs >= endMs; }
};
