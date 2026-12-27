// Writes a new version into the spare half of the flash, and goes back to the old one if the new one doesn't work.
#pragma once
#include "app.h"

static const uint32_t OTA_FROM_FILE = 0xFFFFFFFF;     // stands in for the build number, which a file doesn't tell

void otaStart(App &app);                              // call once at power on
void otaWatch(App &app);                              // call often: decides whether a new version may stay
bool otaRoom();                                       // false when the clock was flashed without a spare half
bool otaIsProgram(const uint8_t *start, size_t length);   // does this file start like MatrixClock.bin?
bool otaBegin(uint32_t size, const char *sha256);          // no fingerprint: only the one inside the file is checked
bool otaWrite(uint8_t *data, size_t length);
bool otaFinish(uint32_t build);                       // checks it and makes it the one that starts next
void otaCancel();
void otaBeforeRestart(const App &app);
