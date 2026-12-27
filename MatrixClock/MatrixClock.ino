// Matrix clock for the ESP32-C3 Super Mini: time, temperature and weather on an 8x32 matrix,
// with alarms and a timer set from a page on the clock's own Wi-Fi.
//
// Arduino IDE: board "MakerGO ESP32 C3 SuperMini", partition scheme "Minimal SPIFFS
// (1.9MB APP with OTA/128KB SPIFFS)". No extra libraries.
// Pins are in config.h and match matrix-clock-wiring.pdf.

#include "app.h"
#include "config.h"
#include "display.h"
#include "input.h"
#include "lock.h"
#include "matrix.h"
#include "online.h"
#include "ota.h"
#include "sound.h"
#include "storage.h"
#include "version.h"
#include <esp_random.h>
#include <esp_timer.h>
#include <sys/time.h>

SemaphoreHandle_t appLock;

static App app;
static Display display;
static Key restartKey(BUTTON_DEBOUNCE_MS, 60000);
static Key touchKeys[3] = {{BUTTON_DEBOUNCE_MS, TOUCH_HOLD_MS}, {BUTTON_DEBOUNCE_MS, TOUCH_HOLD_MS}, {BUTTON_DEBOUNCE_MS, TOUCH_HOLD_MS}};
static const uint8_t TOUCH_PINS[3] = {PIN_TOUCH_1, PIN_TOUCH_2, PIN_TOUCH_3};

// This memory keeps its value through a restart, so the next start knows the button caused it.
static const uint32_t BY_BUTTON = 0xC10C4B07;
RTC_NOINIT_ATTR static uint32_t restartNote;

static bool weakPower = false;       // the last start ended in a power dip

static int64_t nowMs() { return esp_timer_get_time() / 1000; }

static time_t clockNow() {
  time_t t = time(nullptr);
  return t > 1767225600 ? t : 0;     // before 2026 means nobody has set it yet
}

static void nameOwnWifi(Settings &s) {
  static const char *CHARS = "abcdefghjkmnpqrstuvwxyz23456789";   // no look-alikes
  uint64_t chip = ESP.getEfuseMac();
  snprintf(s.apName, sizeof(s.apName), "MatrixClock-%02X%02X", (unsigned)(chip >> 32 & 0xFF), (unsigned)(chip >> 40 & 0xFF));
  for (int i = 0; i < 8; i++) s.apPass[i] = CHARS[esp_random() % strlen(CHARS)];
  s.apPass[8] = '\0';
}

void setup() {
  HWCDCSerial.begin(115200);
  HWCDCSerial.setTxTimeoutMs(0);     // never wait for a computer that isn't there
  appLock = xSemaphoreCreateRecursiveMutex();

  pinMode(PIN_RESTART, INPUT_PULLUP);
  for (uint8_t pin : TOUCH_PINS) pinMode(pin, TOUCH_ACTIVE == HIGH ? INPUT_PULLDOWN : INPUT_PULLUP);
  matrixBegin();
  soundBegin();

  const bool byButton = esp_reset_reason() == ESP_RST_SW && restartNote == BY_BUTTON;
  restartNote = 0;
  weakPower = esp_reset_reason() == ESP_RST_BROWNOUT;

  Running running;
  storageLoad(app, running);
  if (!app.cfg.apName[0] || strlen(app.cfg.apPass) < 8) {
    nameOwnWifi(app.cfg);
    app.dirty |= SAVE_SETTINGS;
  }
  app.begin(running, byButton, nowMs());
  otaStart(app);
  if (weakPower) app.say("Low power: use a stronger USB charger");
  display.begin(nowMs());
  HWCDCSerial.printf("\nMatrix clock %s, %s\n", versionText(FW_BUILD).c_str(), byButton ? "restarted by the button" : weakPower ? "back after a power dip" : "starting");
  onlineBegin(app);
}

static void saveChanges(bool everything) {
  static int64_t since = 0;
  if (!app.dirty) { since = 0; return; }
  if (!since) since = app.now;
  // Moving a slider makes many changes: write once, two seconds after the first. A ring or a timer is saved at once.
  uint8_t what = everything || app.now - since > 2000 ? app.dirty : app.dirty & (SAVE_RUNNING | SAVE_ALARMS);
  if (!what) return;
  storageSave(app, what);
  app.dirty &= ~what;
}

static void restart() {
  soundStop();
  matrixShow(Canvas(), 0, false, false);
  if (app.wantErase) storageErase(); else saveChanges(true);
  otaBeforeRestart(app);
  HWCDCSerial.println("Restarting");
  delay(50);
  restartNote = BY_BUTTON;
  ESP.restart();
}

static void playSounds() {
  static uint32_t rung = 0;
  static bool on = false;
  const int volume = weakPower ? app.cfg.volume * 6 / 10 : app.cfg.volume;   // quieter after a power dip
  if (app.ringing != RING_NONE && (!on || app.ringCount != rung)) {
    soundPlay(app.ringing == RING_ALARM ? app.alarms[app.ringAlarm].sound : 2, volume, true);
    rung = app.ringCount;
    on = true;
  } else if (app.ringing == RING_NONE && on) {
    soundStop();
    on = false;
  }
  app.soundCheck = soundCheck();
  if (app.wantSound >= 0) {
    if (!on) soundPlay(app.wantSound, volume, false);
    app.wantSound = -1;
  }
}

void loop() {
  static uint32_t lastFrame = 0;
  const uint32_t ms = millis();
  {
    Lock lock;
    restartKey.update(digitalRead(PIN_RESTART) == LOW, ms);
    if (restartKey.isDown()) app.restartPressed();
    for (int i = 0; i < 3; i++) app.touch(i, touchKeys[i].update(digitalRead(TOUCH_PINS[i]) == TOUCH_ACTIVE, ms));

    if (app.wantTime) {                                   // the phone's clock, until the internet gives a better time
      struct timeval tv = {(time_t)app.wantTime, 0};
      if (!clockNow()) settimeofday(&tv, nullptr);
      app.wantTime = 0;
    }
    app.tick(nowMs(), clockNow());
    otaWatch(app);
    if (app.updates.phase == UPDATE_READY && !app.restartAt && app.ringing == RING_NONE && !app.snoozeAt) app.restartAt = app.now;
    playSounds();
    if (ms - lastFrame >= FRAME_MS) {
      lastFrame = ms;
      display.draw(app);
      matrixShow(app.frame, app.brightness(), app.cfg.upsideDown, app.cfg.otherPanel);
    }
    if (app.restartAt && app.now - app.restartAt > 1100) restart();
    saveChanges(false);
  }
  delay(4);
}
