// Keeps the settings, the alarms and a running timer in the chip's flash.
#pragma once
#include "app.h"

void storageLoad(App &app, Running &running);
void storageSave(const App &app, uint8_t what);   // Save bits
void storageErase();
