#include "synth.h"
#include "config.h"
#include <math.h>

struct Note { uint16_t at, length; uint8_t pitch; };   // times in ms; pitch as a MIDI note number, 69 = 440 Hz
struct Sound { const char *name; const Note *notes; uint8_t count; uint16_t round; uint8_t voice; };
enum { VOICE_BELL, VOICE_WOOD, VOICE_BEEP };

static const Note SUNRISE[] = {{0, 900, 67}, {450, 900, 72}, {900, 900, 76}, {1350, 1400, 79}, {2300, 900, 76}, {2750, 1700, 84}};
static const Note MARIMBA[] = {{0, 300, 72}, {180, 300, 76}, {360, 300, 79}, {540, 300, 76}, {720, 300, 81}, {900, 300, 79}, {1080, 500, 76}, {1440, 500, 72}};
static const Note DIGITAL[] = {{0, 90, 88}, {140, 90, 88}, {280, 90, 88}, {420, 90, 88}};
static const Note BELLS[]   = {{0, 1200, 83}, {600, 1400, 79}};
static const Note ARCADE[]  = {{0, 80, 64}, {90, 80, 67}, {180, 80, 72}, {270, 80, 76}, {360, 80, 79}, {450, 220, 84}, {720, 80, 79}, {810, 260, 84}};

#define NOTES(n) n, sizeof(n) / sizeof(n[0])
static const Sound SOUNDS[SOUND_COUNT] = {
  {"Sunrise", NOTES(SUNRISE), 4800, VOICE_BELL},
  {"Marimba", NOTES(MARIMBA), 2400, VOICE_WOOD},
  {"Digital", NOTES(DIGITAL), 1100, VOICE_BEEP},
  {"Bells",   NOTES(BELLS),   2300, VOICE_BELL},
  {"Arcade",  NOTES(ARCADE),  1700, VOICE_BEEP},
};

const char *soundName(int s) { return s >= 0 && s < SOUND_COUNT ? SOUNDS[s].name : ""; }

// The ESP32-C3 has no floating point unit, so samples are made with whole numbers and a sine table.
// Only the slow parts (pitch and loudness) use floats, once per block.
static const int BLOCK = 32;
static int16_t sineTable[256];

void Synth::start(int s, int volume, bool rep) {
  if (!sineTable[64]) for (int i = 0; i < 256; i++) sineTable[i] = (int16_t)lroundf(32767 * sinf(i * 6.2831853f / 256));
  sound = s >= 0 && s < SOUND_COUNT ? s : 0;
  if (volume < 0) volume = 0;
  if (volume > 100) volume = 100;
  float v = volume / 100.0f;
  loudness = v * v * MAX_LOUDNESS;    // squared, because ears hear loudness that way
  repeat = rep;
  pos = total = 0;
  note = -1;
  for (int i = 0; i < 2; i++) phase[i] = step[i] = level[i] = levelStep[i] = 0;
  playing = true;
}

void Synth::nextBlock() {
  const Sound &s = SOUNDS[sound];
  const uint32_t end = pos + BLOCK;                          // loudness is aimed at the end of the block
  const float ms = end * 1000.0f / SOUND_RATE;
  int n = -1;
  for (int k = 0; k < s.count && s.notes[k].at <= ms; k++) n = k;   // the newest note wins
  float target[2] = {0, 0};
  if (n >= 0) {
    const Note &q = s.notes[n];
    if (n != note) {
      note = n;
      float hz = 440.0f * powf(2.0f, (q.pitch - 69) / 12.0f);
      float over = s.voice == VOICE_BELL ? 2.76f : s.voice == VOICE_WOOD ? 4.0f : 3.0f;
      step[0] = (uint32_t)(hz / SOUND_RATE * 4294967296.0f);
      step[1] = (uint32_t)(hz * over / SOUND_RATE * 4294967296.0f);
      phase[0] = phase[1] = 0;
      level[0] = level[1] = 0;
    }
    float t = (ms - q.at) / 1000.0f;
    float left = q.length / 1000.0f - t;
    if (n + 1 < s.count) {                                   // the next note cuts this one off: fade out before it
      float gap = (s.notes[n + 1].at - ms) / 1000.0f - 0.0015f;
      if (gap < left) left = gap;
    }
    float over = (s.round - ms) / 1000.0f - 0.0015f;
    if (over < left) left = over;
    float fade = left <= 0 ? 0 : left < 0.012f ? left / 0.012f : 1;
    float grow = repeat ? 0.35f + 0.65f * total / (20.0f * SOUND_RATE) : 1;
    if (grow > 1) grow = 1;
    float all = loudness * grow * fade;
    if (s.voice == VOICE_BEEP)      { target[0] = 0.80f * all;                   target[1] = 0.20f * all; }
    else if (s.voice == VOICE_WOOD) { target[0] = 0.85f * all * expf(-9 * t);    target[1] = 0.15f * all * expf(-39 * t); }
    else                            { target[0] = 0.78f * all * expf(-3 * t);    target[1] = 0.22f * all * expf(-9 * t); }
  }
  for (int i = 0; i < 2; i++) levelStep[i] = ((int32_t)(target[i] * 65536) - level[i]) / BLOCK;
}

void Synth::render(int16_t *out, int samples) {
  const uint32_t round = (uint32_t)SOUNDS[sound].round * SOUND_RATE / 1000 / BLOCK * BLOCK;
  for (int i = 0; i < samples; i++) {
    if (!playing) { out[i] = 0; continue; }
    if (pos % BLOCK == 0) nextBlock();
    int32_t y = 0;
    for (int k = 0; k < 2; k++) {
      level[k] += levelStep[k];
      phase[k] += step[k];
      y += (sineTable[phase[k] >> 24] * (level[k] >> 2)) >> 14;
    }
    out[i] = (int16_t)y;
    total++;
    if (++pos >= round) {
      pos = 0;
      note = -1;
      if (!repeat) playing = false;
    }
  }
}
