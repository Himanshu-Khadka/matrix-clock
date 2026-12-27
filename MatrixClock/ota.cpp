#include "ota.h"
#include "config.h"
#include "version.h"
#include <Arduino.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_ota_ops.h>

// The core would accept a new version the moment it starts. This makes it wait until otaWatch() is happy.
// Until then any restart, crash or power cut brings the old version back.
extern "C" bool verifyRollbackLater() { return true; }

static const char *NS = "clockupdate";   // apart from the settings, so erasing those doesn't touch it

static uint32_t recall(const char *key) {
  Preferences p;
  if (!p.begin(NS, true)) return 0;
  uint32_t v = p.getUInt(key, 0);
  p.end();
  return v;
}

static void remember(const char *key, uint32_t value) {
  Preferences p;
  if (!p.begin(NS, false)) return;
  p.putUInt(key, value);
  p.end();
}

static bool pending() {
  esp_ota_img_states_t state;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
}

static void accept() {
  esp_ota_mark_app_valid_cancel_rollback();
  remember("trying", 0);
}

void otaStart(App &app) {
  const uint32_t trying = recall("trying");
  app.updates.badBuild = recall("bad");
  app.updates.onTrial = pending();
  if (trying == OTA_FROM_FILE) {
    if (!app.updates.onTrial) {          // no version is on trial, so the one from the file was undone
      app.updates.problem = "The version from your file didn't work, so the clock went back to this one.";
      remember("trying", 0);
      app.say("Update undone");
    }
  } else if (trying && trying != FW_BUILD) {    // the version we installed isn't the one running: it was undone
    app.updates.badBuild = trying;
    app.updates.problem = "The last version didn't work, so the clock went back to this one.";
    remember("bad", trying);
    remember("trying", 0);
    app.say("Update undone");
  }
  if (app.updates.onTrial && !trying) accept();   // put there by a USB cable, not by us
  if (trying == FW_BUILD && trying && !app.updates.onTrial) remember("trying", 0);
  app.updates.onTrial = pending();
}

void otaWatch(App &app) {
  if (!app.updates.onTrial) return;
  // It must run for a while and reach the home Wi-Fi, because without that it could never be replaced again.
  const bool connected = !app.cfg.wifiSsid[0] || app.net == NET_ONLINE;
  if (millis() > UPDATE_TRIAL_MS && connected) {
    accept();
    app.updates.onTrial = false;
    app.say("Updated");
  } else if (millis() > UPDATE_GIVE_UP_MS) {
    HWCDCSerial.println("[update] this version can't get online, going back");
    esp_ota_mark_app_invalid_rollback_and_reboot();
  }
}

void otaBeforeRestart(const App &app) {
  if (app.updates.onTrial && app.net == NET_ONLINE) accept();   // someone pressed restart early: it works well enough
}

bool otaRoom() {
  const esp_partition_t *next = esp_ota_get_next_update_partition(nullptr);
  return next && next != esp_ota_get_running_partition();
}

bool otaIsProgram(const uint8_t *start, size_t length) {
  static const uint8_t MARK[] = {0x32, 0x54, 0xCD, 0xAB};   // every ESP32 program has it here; a whole-flash file doesn't
  return length >= 36 && start[0] == 0xE9 && !memcmp(start + 32, MARK, sizeof(MARK));
}

bool otaBegin(uint32_t size, const char *sha256) {
  return otaRoom() && Update.begin(size, U_FLASH) && (!sha256[0] || Update.setSHA256(sha256));
}

bool otaWrite(uint8_t *data, size_t length) { return Update.write(data, length) == length; }

bool otaFinish(uint32_t build) {
  remember("trying", build);                       // noted first, so the new version can never start without being on trial
  if (Update.end()) return true;
  HWCDCSerial.printf("[update] refused: %s\n", Update.errorString());
  remember("trying", 0);
  return false;
}

void otaCancel() { Update.abort(); }
