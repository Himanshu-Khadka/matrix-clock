#include "json.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static const char *space(const char *p) {
  while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
  return p;
}

static const char *skipText(const char *p) {   // p is on the opening quote
  for (p++; *p && *p != '"'; p++) if (*p == '\\' && p[1]) p++;
  return *p ? p + 1 : p;
}

static const char *skipValue(const char *p) {
  p = space(p);
  if (*p == '"') return skipText(p);
  if (*p == '{' || *p == '[') {
    int depth = 0;
    while (*p) {
      if (*p == '"') { p = skipText(p); continue; }
      if (*p == '{' || *p == '[') depth++;
      if (*p == '}' || *p == ']') { if (--depth == 0) return p + 1; }
      p++;
    }
    return p;
  }
  while (*p && *p != ',' && *p != '}' && *p != ']') p++;
  return p;
}

const char *jsonFind(const char *p, const char *key) {
  if (!p) return nullptr;
  p = space(p);
  if (*p != '{') return nullptr;
  p = space(p + 1);
  size_t n = strlen(key);
  while (*p == '"') {
    const char *name = p + 1;
    const char *end = skipText(p);
    p = space(end);
    if (*p != ':') return nullptr;
    p = space(p + 1);
    if ((size_t)(end - 1 - name) == n && !strncmp(name, key, n)) return p;
    p = space(skipValue(p));
    if (*p != ',') return nullptr;
    p = space(p + 1);
  }
  return nullptr;
}

const char *jsonNext(const char *p) {
  if (!p) return nullptr;
  p = space(p);
  if (*p == '[') { p = space(p + 1); return *p && *p != ']' ? p : nullptr; }
  p = space(skipValue(p));
  return *p == ',' ? space(p + 1) : nullptr;
}

bool jsonNumber(const char *p, double &out) {
  if (!p || !(*p == '-' || (*p >= '0' && *p <= '9'))) return false;
  char *end;
  double v = strtod(p, &end);
  if (end == p) return false;
  out = v;
  return true;
}

bool jsonText(const char *p, char *out, int len) {
  if (len) out[0] = '\0';
  if (!p || *p != '"') return false;
  int n = 0;
  for (p++; *p && *p != '"';) {
    char part[4];
    int size = 0;
    if (*p == '\\') {
      p++;
      if (!*p) break;
      if (*p == 'u' && strlen(p) >= 5) {
        char hex[5] = {p[1], p[2], p[3], p[4], 0};
        unsigned c = strtoul(hex, nullptr, 16);
        p += 5;
        if (c < 32) continue;
        if (c < 0x80) part[size++] = c;
        else if (c < 0x800) { part[size++] = 0xC0 | c >> 6; part[size++] = 0x80 | (c & 63); }
        else if (c < 0xD800 || c > 0xDFFF) { part[size++] = 0xE0 | c >> 12; part[size++] = 0x80 | (c >> 6 & 63); part[size++] = 0x80 | (c & 63); }
        else continue;
      } else {
        char c = *p++;
        if (c == 'n' || c == 'r' || c == 't' || c == 'b' || c == 'f') c = ' ';
        part[size++] = c;
      }
    } else {
      part[size++] = *p++;
      while (((unsigned char)*p & 0xC0) == 0x80 && size < 4) part[size++] = *p++;
    }
    if (n + size >= len) break;
    memcpy(out + n, part, size);
    n += size;
  }
  if (len) out[n] = '\0';
  return true;
}

std::string jsonQuote(const char *s) {
  std::string o = "\"";
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
    else if (c < 32) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
    else o += (char)c;
  }
  return o + "\"";
}
