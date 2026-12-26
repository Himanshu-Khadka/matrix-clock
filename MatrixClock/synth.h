// The alarm sounds, worked out note by note instead of stored as recordings. No hardware here.
#pragma once
#include <stdint.h>

// The MAX98357A only plays 8000, 16000, 32000, 44100, 48000, 88200 or 96000. It does not support 22050 or 24000.
static const int SOUND_RATE = 16000;
static const int SOUND_COUNT = 5;

const char *soundName(int sound);

class Synth {
 public:
  void start(int sound, int volume, bool repeat);    // volume 0..100; an alarm that repeats starts soft and grows
  void stop() { playing = false; }
  bool active() const { return playing; }
  void render(int16_t *out, int samples);            // mono; silence when nothing is playing
 private:
  void nextBlock();        // works out the note and loudness for the next few samples
  int      sound = 0;
  float    loudness = 0;
  bool     repeat = false, playing = false;
  uint32_t pos = 0;        // samples since the start of this round
  uint32_t total = 0;      // samples since start()
  int      note = -1;
  uint32_t phase[2] = {0, 0}, step[2] = {0, 0};
  int32_t  level[2] = {0, 0}, levelStep[2] = {0, 0};   // loudness of the two sine waves, 16.16 fixed point
};
