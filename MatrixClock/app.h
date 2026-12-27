// The clock's brain: what is ringing, what the timer does, what each touch means.
// No hardware here. MatrixClock.ino feeds it the time and the buttons, then carries out what it asks for.
#pragma once
#include <string>
#include <vector>
#include "canvas.h"
#include "input.h"
#include "schedule.h"
#include "settings.h"
#include "update.h"
#include "weather.h"

enum NetState : uint8_t { NET_NONE, NET_CONNECTING, NET_ONLINE, NET_FAILED };
enum RingKind : uint8_t { RING_NONE, RING_ALARM, RING_TIMER };
enum Job      : uint8_t { JOB_IDLE, JOB_WANTED, JOB_BUSY, JOB_DONE, JOB_FAILED };

// What the last sound told about the amplifier's wires. The bits above SOUND_BITS count the sounds.
enum SoundCheck : uint32_t { SOUND_NO_START = 1, SOUND_NO_FLOW = 2, SOUND_BCLK_STUCK = 4, SOUND_LRC_STUCK = 8, SOUND_DIN_STUCK = 16, SOUND_BITS = 0xFF };

enum Save : uint8_t { SAVE_SETTINGS = 1, SAVE_ALARMS = 2, SAVE_RUNNING = 4 };

struct FoundWifi { std::string name; int signal; bool open; };

// What was going on, so a restart or a power cut in the middle doesn't lose it.
struct Running {
  uint8_t  timerState = 0;
  uint32_t timerTotal = 300;
  uint32_t timerLeft = 0;     // seconds, when paused
  uint32_t timerEnd = 0;      // clock time it ends, when running
  uint8_t  ringKind = 0;
  uint8_t  ringAlarm = 0;
  uint32_t ringAt = 0;        // clock time it started ringing
};

struct App {
  // Kept in flash
  Settings  cfg;
  Alarm     alarms[MAX_ALARMS];
  Running   saved;
  uint8_t   dirty = 0;               // Save bits still to be written

  // Live
  Countdown timer;
  Weather   weather;
  Updates   updates;
  int64_t   now = 0;                 // ms since power on
  time_t    clock = 0;               // the time, or 0 while it isn't known
  RingKind  ringing = RING_NONE;
  int       ringAlarm = 0;
  int64_t   ringSince = 0;
  uint32_t  ringCount = 0;           // goes up with every new ring
  int64_t   snoozeAt = 0;            // when a snoozed alarm rings again, 0 = none
  int64_t   restartAt = 0;           // set once the restart button is pressed

  // Wi-Fi, filled in by online.cpp
  NetState  net = NET_NONE;
  std::string ip;
  int       signal = 0;

  // Asks for the parts that own the hardware
  bool      wantConnect = false;     // Wi-Fi details changed
  bool      wantNewAp = false;       // the clock's own Wi-Fi changed
  bool      wantWeather = false;
  bool      wantErase = false;
  bool      wantCheck = false;       // look for a new version now
  bool      wantInstall = false;     // and install it even if the clock would wait
  uint32_t  wantTime = 0;            // the phone's time, used until the internet gives a better one
  int       wantSound = -1;          // try out a sound
  uint32_t  soundCheck = 0;          // how the last sound went
  Job       scan = JOB_IDLE;
  std::vector<FoundWifi> networks;
  Job       places = JOB_IDLE;
  std::string placesSearch, placesFound = "[]";

  // For the display
  std::string note;                  // a short message on top of everything else
  uint32_t  noteCount = 0;
  uint32_t  pageCount = 0;           // goes up when someone asks for the next page
  uint32_t  connectCount = 0;        // goes up when a new connection should be shown
  Canvas    frame;                   // the picture on the matrix right now

  void begin(const Running &running, bool restartedByButton, int64_t nowMs);
  void tick(int64_t nowMs, time_t clockNow);

  void touch(int sensor, Press press);          // sensor 0..2, left to right
  void restartPressed();
  void ring(RingKind kind, int alarm);
  void stopRinging();
  void snooze();
  void say(const std::string &text) { note = text; noteCount++; }

  void timerStart(uint32_t seconds);
  void timerPause();
  void timerResume();
  void timerAdd(uint32_t seconds);
  void timerCancel();
  void useZone();                               // applies cfg.zone
  bool isNight() const;
  bool newVersion() const;                      // GitHub has a newer one than this
  bool goodMoment() const;                      // nothing is ringing, counting down or about to ring
  bool mayInstall() const;                      // install it now?
  int  brightness() const { return isNight() ? cfg.nightBrightness : cfg.brightness; }
  std::string howToJoin() const;
  std::string clockText(int hour, int minute, bool withAmPm) const;

 private:
  AlarmWatch watch;
  Running    restore;
  bool       restoring = false, dropRing = false, hadTime = false;
  void timerChanged();
};
