// The display, the web page and the weather run side by side. Whoever touches the App holds this lock.
#pragma once
#include <Arduino.h>

extern SemaphoreHandle_t appLock;

struct Lock {
  Lock()  { xSemaphoreTakeRecursive(appLock, portMAX_DELAY); }
  ~Lock() { xSemaphoreGiveRecursive(appLock); }
};
