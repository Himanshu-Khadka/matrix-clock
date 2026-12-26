#include "schedule.h"

static const int CATCH_UP_MINUTES = 5;   // still ring an alarm that was missed by this much

static int32_t daysSince1970(int y, int m, int d) {   // Gregorian calendar
  y -= m <= 2;
  int era = y / 400;
  int yoe = y - era * 400;
  int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

uint32_t localMinute(time_t t) {
  struct tm lt;
  localtime_r(&t, &lt);
  return (uint32_t)daysSince1970(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday) * 1440u + lt.tm_hour * 60 + lt.tm_min;
}

static uint16_t dueAt(uint32_t local, Alarm *alarms, int count) {
  uint16_t due = 0;
  int minute = local % 1440;
  int weekday = (local / 1440 + 4) % 7;   // 1 January 1970 was a Thursday
  for (int i = 0; i < count; i++) {
    Alarm &a = alarms[i];
    if (!a.used || !a.on || a.hour * 60 + a.minute != minute) continue;
    if (a.days && !(a.days >> weekday & 1)) continue;
    if (a.lastFired == local) continue;
    a.lastFired = local;
    if (!a.days) a.on = false;
    due |= 1 << i;
  }
  return due;
}

uint16_t AlarmWatch::check(time_t now, Alarm *alarms, int count) {
  int64_t minute = now / 60;
  if (minute == lastMinute) return 0;
  int64_t from = minute;
  if (lastMinute) {
    if (minute < lastMinute && lastMinute - minute <= CATCH_UP_MINUTES) return 0;   // small step back: already checked
    if (minute > lastMinute && minute - lastMinute <= CATCH_UP_MINUTES) from = lastMinute + 1;
  }
  uint16_t due = 0;
  for (int64_t m = from; m <= minute; m++) {
    uint32_t local = localMinute((time_t)(m * 60));
    uint32_t first = local;
    // When the clocks go forward an hour is skipped. Alarms set inside it still ring.
    if (m == lastMinute + 1 && local > lastLocal + 1 && local - lastLocal <= 181) first = lastLocal + 1;
    for (uint32_t l = first; l <= local; l++) due |= dueAt(l, alarms, count);
    lastMinute = m;
    lastLocal = local;
  }
  return due;
}

time_t nextAlarm(time_t now, const Alarm *alarms, int count, int *which) {
  time_t best = 0;
  struct tm today;
  localtime_r(&now, &today);
  for (int i = 0; i < count; i++) {
    const Alarm &a = alarms[i];
    if (!a.used || !a.on) continue;
    for (int d = 0; d <= 7; d++) {
      struct tm t = today;
      t.tm_mday += d;
      t.tm_hour = a.hour;
      t.tm_min = a.minute;
      t.tm_sec = 0;
      t.tm_isdst = -1;
      time_t at = mktime(&t);
      if (at <= now || (a.days && !(a.days >> t.tm_wday & 1))) continue;
      if (!best || at < best) { best = at; if (which) *which = i; }
      break;
    }
  }
  return best;
}

bool inNight(int m, int from, int to) {
  if (from == to) return false;
  return from < to ? (m >= from && m < to) : (m >= from || m < to);
}

void Countdown::start(uint32_t seconds, int64_t nowMs) {
  if (seconds < 1) seconds = 1;
  if (seconds > MAX_TIMER_S) seconds = MAX_TIMER_S;
  total = seconds;
  endMs = nowMs + (int64_t)seconds * 1000;
  state = RUNNING;
}

void Countdown::pause(int64_t nowMs) {
  if (state != RUNNING) return;
  leftMs = msLeft(nowMs);
  state = PAUSED;
}

void Countdown::resume(int64_t nowMs) {
  if (state != PAUSED) return;
  endMs = nowMs + leftMs;
  state = RUNNING;
}

void Countdown::add(uint32_t seconds, int64_t nowMs) {
  if (state == IDLE) { start(seconds, nowMs); return; }
  int64_t left = msLeft(nowMs) + (int64_t)seconds * 1000;
  if (left > (int64_t)MAX_TIMER_S * 1000) left = (int64_t)MAX_TIMER_S * 1000;
  if (state == RUNNING) endMs = nowMs + left; else leftMs = left;
  if (left > (int64_t)total * 1000) total = (uint32_t)((left + 999) / 1000);
}

int64_t Countdown::msLeft(int64_t nowMs) const {
  if (state == IDLE) return 0;
  int64_t left = state == RUNNING ? endMs - nowMs : leftMs;
  return left > 0 ? left : 0;
}
