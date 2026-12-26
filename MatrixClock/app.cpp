#include "app.h"
#include "config.h"
#include "version.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint32_t STILL_MATTERS_S = 600;   // after a power cut, ring for something missed by up to this long

void App::useZone() {
  setenv("TZ", cfg.zone, 1);
  tzset();
  watch.forget();
}

void App::begin(const Running &r, bool byButton, int64_t nowMs) {
  now = nowMs;
  saved = restore = r;
  restoring = true;
  dropRing = byButton;               // pressing the button while it rings also silences it
  timer.total = r.timerTotal ? r.timerTotal : 300;
  if (r.timerState == Countdown::PAUSED && r.timerLeft) {
    timer.state = Countdown::PAUSED;
    timer.leftMs = (int64_t)r.timerLeft * 1000;
  }
  useZone();
}

void App::tick(int64_t nowMs, time_t clockNow) {
  now = nowMs;
  clock = clockNow;

  if (clock && !hadTime) {           // the time just became known: pick up what a restart interrupted
    hadTime = true;
    if (restoring) {
      restoring = false;
      const uint32_t t = (uint32_t)clock;
      if (restore.timerState == Countdown::RUNNING && restore.timerEnd && timer.state == Countdown::IDLE) {
        if (restore.timerEnd > t && restore.timerEnd - t <= MAX_TIMER_S) {
          timer.state = Countdown::RUNNING;
          timer.endMs = now + (int64_t)(restore.timerEnd - t) * 1000;
        } else {
          timerChanged();            // it ran out while the clock was off: forget it, but ring if that was just now
          if (restore.timerEnd <= t && t - restore.timerEnd < STILL_MATTERS_S) ring(RING_TIMER, 0);
        }
      }
      if (restore.ringKind && !dropRing && t >= restore.ringAt && t - restore.ringAt < STILL_MATTERS_S && ringing == RING_NONE) {
        ring((RingKind)restore.ringKind, restore.ringAlarm);
      }
    }
    if (timer.state == Countdown::RUNNING) timerChanged();   // now its end can be saved as a clock time
  }

  if (timer.done(now)) {
    timer.cancel();
    timerChanged();
    ring(RING_TIMER, 0);
  }
  if (snoozeAt && now >= snoozeAt) {
    snoozeAt = 0;
    ring(RING_ALARM, ringAlarm);
  }
  if (clock) {
    uint16_t due = watch.check(clock, alarms, MAX_ALARMS);
    if (due) {
      dirty |= SAVE_ALARMS;
      for (int i = 0; i < MAX_ALARMS; i++) if (due >> i & 1) { ring(RING_ALARM, i); break; }
    }
  }
  if (ringing != RING_NONE && now - ringSince >= (int64_t)RING_LIMIT_MS) stopRinging();
}

void App::ring(RingKind kind, int alarm) {
  ringing = kind;
  if (kind == RING_ALARM) { ringAlarm = alarm >= 0 && alarm < MAX_ALARMS ? alarm : 0; snoozeAt = 0; }
  ringSince = now;
  ringCount++;
  saved.ringKind = kind;
  saved.ringAlarm = ringAlarm;
  saved.ringAt = (uint32_t)clock;
  dirty |= SAVE_RUNNING;
}

void App::stopRinging() {
  if (ringing == RING_NONE && !snoozeAt) return;
  ringing = RING_NONE;
  snoozeAt = 0;
  saved.ringKind = RING_NONE;
  dirty |= SAVE_RUNNING;
}

void App::snooze() {
  if (ringing != RING_ALARM) { stopRinging(); return; }
  stopRinging();
  snoozeAt = now + (int64_t)cfg.snoozeMinutes * 60000;
  say("Snooze " + std::to_string(cfg.snoozeMinutes) + " min");
}

void App::timerChanged() {
  saved.timerState = timer.state;
  saved.timerTotal = timer.total;
  saved.timerLeft = timer.secondsLeft(now);
  saved.timerEnd = timer.state == Countdown::RUNNING && clock ? (uint32_t)clock + saved.timerLeft : 0;
  dirty |= SAVE_RUNNING;
}

void App::timerStart(uint32_t s) { if (ringing == RING_TIMER) stopRinging(); restore.timerState = 0; timer.start(s, now); timerChanged(); }
void App::timerPause()  { timer.pause(now); timerChanged(); }
void App::timerResume() { timer.resume(now); timerChanged(); }
void App::timerAdd(uint32_t s) { if (ringing == RING_TIMER) stopRinging(); restore.timerState = 0; timer.add(s, now); timerChanged(); }
void App::timerCancel() { restore.timerState = 0; timer.cancel(); timerChanged(); }

bool App::newVersion() const { return updates.latest.build > FW_BUILD; }

bool App::goodMoment() const {
  if (!clock || restartAt || ringing != RING_NONE || snoozeAt || timer.state == Countdown::RUNNING) return false;
  time_t next = nextAlarm(clock, alarms, MAX_ALARMS, nullptr);
  return !next || next - clock > UPDATE_CLEAR_S;
}

bool App::mayInstall() const {
  if (!newVersion() || restartAt || ringing != RING_NONE) return false;
  if (wantInstall) return true;
  // A version made on your own computer stays until you ask, so an update can't wipe out what you are trying.
  return cfg.autoUpdate && FW_BUILD > 0 && updates.latest.build != updates.badBuild && goodMoment();
}

bool App::isNight() const {
  return cfg.nightOn && clock && inNight(localMinute(clock) % 1440, cfg.nightFrom, cfg.nightTo);
}

std::string App::clockText(int hour, int minute, bool withAmPm) const {
  char b[16];
  if (cfg.clock24) snprintf(b, sizeof(b), "%02d:%02d", hour, minute);
  else snprintf(b, sizeof(b), "%d:%02d%s", hour % 12 ? hour % 12 : 12, minute, !withAmPm ? "" : hour < 12 ? " AM" : " PM");
  return b;
}

std::string App::howToJoin() const {
  return std::string("Join Wi-Fi ") + cfg.apName + "   Password " + cfg.apPass + "   Then open 192.168.4.1";
}

void App::restartPressed() {
  if (restartAt) return;
  stopRinging();
  restartAt = now;
}

void App::touch(int sensor, Press press) {
  if (press == PRESS_NONE || restartAt) return;
  if (cfg.swapTouch) sensor = 2 - sensor;

  if (ringing != RING_NONE) {          // any sensor works, so nobody has to aim while half asleep
    if (press == PRESS_HOLD) { stopRinging(); say("Off"); }
    else snooze();                     // for the timer this simply stops it
    return;
  }

  if (sensor == 0) {
    if (press == PRESS_TAP) pageCount++;
    else say(howToJoin());
  } else if (sensor == 1) {
    if (press == PRESS_HOLD) {
      if (timer.state != Countdown::IDLE) { timerCancel(); say("Timer off"); }
    } else if (timer.state == Countdown::IDLE) timerStart(timer.total ? timer.total : 300);
    else if (timer.state == Countdown::RUNNING) timerPause();
    else timerResume();
  } else {
    if (press == PRESS_TAP) {
      uint8_t &level = isNight() ? cfg.nightBrightness : cfg.brightness;
      level = level >= MAX_BRIGHTNESS ? 0 : level + 1;
      dirty |= SAVE_SETTINGS;
      say("Light " + std::to_string(level + 1));
    } else {
      int i = 0;
      if (snoozeAt) { say("Snoozing " + std::to_string((snoozeAt - now + 59999) / 60000) + " min"); return; }
      time_t at = clock ? nextAlarm(clock, alarms, MAX_ALARMS, &i) : 0;
      if (!at) { say("No alarm"); return; }
      static const char *DAY[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
      struct tm t;
      localtime_r(&at, &t);
      say(std::string("Alarm ") + DAY[t.tm_wday] + " " + clockText(t.tm_hour, t.tm_min, true));
    }
  }
}
