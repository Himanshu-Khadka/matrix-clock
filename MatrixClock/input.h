// Turns a noisy button or touch sensor into single taps and holds. No hardware here.
#pragma once
#include <stdint.h>

enum Press : uint8_t { PRESS_NONE, PRESS_TAP, PRESS_HOLD };

class Key {
 public:
  Key(uint32_t debounceMs, uint32_t holdMs) : debounce(debounceMs), hold(holdMs) {}
  // A tap is reported on release, a hold as soon as it has lasted long enough.
  // A key that is already down at power on is ignored until it is let go.
  Press update(bool raw, uint32_t now) {
    if (raw != lastRaw) { lastRaw = raw; changedAt = now; }
    if (now - changedAt < debounce) return PRESS_NONE;
    if (raw != down) {
      down = raw;
      if (down) { downAt = now; held = false; return PRESS_NONE; }
      if (!armed) { armed = true; return PRESS_NONE; }
      return held ? PRESS_NONE : PRESS_TAP;
    }
    if (!down) armed = true;
    if (down && armed && !held && now - downAt >= hold) { held = true; return PRESS_HOLD; }
    return PRESS_NONE;
  }
  bool isDown() const { return down && armed; }
 private:
  uint32_t debounce, hold;
  uint32_t changedAt = 0, downAt = 0;
  bool lastRaw = false, down = false, held = false, armed = false;
};
