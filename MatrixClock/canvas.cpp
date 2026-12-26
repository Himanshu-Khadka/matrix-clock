#include "canvas.h"

static const Glyph *find(const Font &f, char c) {
  uint8_t u = (uint8_t)c;
  if (u < f.first || u > f.last) return nullptr;
  return &f.index[u - f.first];
}

int Canvas::letter(const Font &f, char c, int x, int y, int clipTop, int clipBottom) {
  const Glyph *g = find(f, c);
  if (!g) return 0;
  for (int i = 0; i < g->width; i++) {
    uint8_t bits = f.data[g->start + i];
    for (int j = 0; j < 8; j++) {
      if ((bits >> j & 1) && y + j >= clipTop && y + j <= clipBottom) set(x + i, y + j);
    }
  }
  return g->width;
}

int Canvas::text(const Font &f, const char *s, int x, int y) {
  for (; *s; s++) {
    int w = letter(f, *s, x, y);
    if (w) x += w + 1;
  }
  return x;
}

int textWidth(const Font &f, const char *s) {
  int w = 0;
  for (; *s; s++) {
    const Glyph *g = find(f, *s);
    if (g && g->width) w += g->width + 1;
  }
  return w ? w - 1 : 0;
}

int centered(const Font &f, const char *s, int left, int width) {
  return left + (width - textWidth(f, s)) / 2;
}

void plainText(const char *in, char *out, int len) {
  // Letters U+00C0 to U+00FF without their accents.
  static const char *BASE = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
  int n = 0;
  while (*in && n < len - 1) {
    uint8_t c = (uint8_t)*in++;
    if (c >= 32 && c < 127) { out[n++] = (char)c; continue; }
    if (c == 0xC3 && ((uint8_t)*in & 0xC0) == 0x80) { out[n++] = BASE[(uint8_t)*in++ & 0x3F]; continue; }
    while (((uint8_t)*in & 0xC0) == 0x80) in++;   // skip the rest of a sign the font does not have
  }
  out[n] = '\0';
}

float progress(uint32_t t, uint32_t from, uint32_t length) {
  if (t <= from) return 0;
  if (t >= from + length) return 1;
  return (float)(t - from) / (float)length;
}

float easeOut(float p) { return 1 - (1 - p) * (1 - p) * (1 - p); }

float bounce(float p) {
  if (p < 0.55f) return (p / 0.55f) * (p / 0.55f);
  if (p < 0.85f) { float q = (p - 0.70f) / 0.15f; return 0.80f + 0.20f * q * q; }
  float q = (p - 0.925f) / 0.075f;
  return 0.95f + 0.05f * q * q;
}

uint32_t scatter(uint32_t x, uint32_t y, uint32_t seed) {
  uint32_t h = x * 374761393u + y * 668265263u + seed * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
