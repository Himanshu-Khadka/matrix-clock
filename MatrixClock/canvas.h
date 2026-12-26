// A 32x8 picture and the few drawing tools the scenes need. No hardware here.
#pragma once
#include <stdint.h>
#include "font.h"

static const int W = 32;
static const int H = 8;

struct Canvas {
  uint32_t row[H] = {0};   // bit 31 is the left column

  void clear() { for (int y = 0; y < H; y++) row[y] = 0; }
  bool get(int x, int y) const { return x >= 0 && x < W && y >= 0 && y < H && (row[y] >> (31 - x) & 1); }
  void set(int x, int y, bool on = true) {
    if (x < 0 || x >= W || y < 0 || y >= H) return;
    uint32_t bit = 1UL << (31 - x);
    if (on) row[y] |= bit; else row[y] &= ~bit;
  }
  void box(int x, int y, int w, int h, bool on = true) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) set(x + i, y + j, on);
  }
  void icon(const uint8_t rows[8], int x, int y) {   // 8x8, bit 7 is the left column
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if (rows[j] >> (7 - i) & 1) set(x + i, y + j);
  }
  // Draws one letter and returns its width. Rows outside clipTop..clipBottom stay untouched.
  int letter(const Font &f, char c, int x, int y, int clipTop = 0, int clipBottom = H - 1);
  // Draws text with one empty column between letters and returns the x after it.
  int text(const Font &f, const char *s, int x, int y);
};

int  textWidth(const Font &f, const char *s);
int  centered(const Font &f, const char *s, int left = 0, int width = W);   // x that centres s
void plainText(const char *utf8, char *out, int len);   // é becomes e; signs the font lacks are dropped

// 0..1 progress helpers
float progress(uint32_t t, uint32_t from, uint32_t length);
float easeOut(float p);
float bounce(float p);
uint32_t scatter(uint32_t x, uint32_t y, uint32_t seed);   // repeatable random number
