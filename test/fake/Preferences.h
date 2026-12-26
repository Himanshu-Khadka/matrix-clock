// Stands in for the ESP32's flash storage in the PC tests. What is written stays until clear(), like on the chip.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

struct String : std::string { using std::string::string; String(const std::string &s) : std::string(s) {} };

class Preferences {
 public:
  static std::map<std::string, std::string> &flash() { static std::map<std::string, std::string> f; return f; }
  static int &writes() { static int n = 0; return n; }
  bool begin(const char *ns, bool readOnly) { ro = readOnly; if (strlen(ns) > 15) return false; return !readOnly || !flash().empty(); }
  void end() {}
  void clear() { flash().clear(); }
  bool isKey(const char *k) { return flash().count(k); }
  String getString(const char *k, const char *d) { return isKey(k) ? String(flash()[k]) : String(d); }
  void putString(const char *k, const char *v) { put(k, v, strlen(v)); }
  size_t getBytesLength(const char *k) { return isKey(k) ? flash()[k].size() : 0; }
  size_t getBytes(const char *k, void *b, size_t n) { memcpy(b, flash()[k].data(), n); return n; }
  void putBytes(const char *k, const void *b, size_t n) { put(k, b, n); }
#define KIND(Name, T) \
  T get##Name(const char *k, T d) { if (getBytesLength(k) != sizeof(T)) return d; T v; getBytes(k, &v, sizeof v); return v; } \
  void put##Name(const char *k, T v) { put(k, &v, sizeof v); }
  KIND(Float, float) KIND(Bool, bool) KIND(UChar, uint8_t) KIND(UShort, uint16_t) KIND(UInt, uint32_t)
 private:
  bool ro = false;
  void put(const char *k, const void *b, size_t n) {
    if (ro || strlen(k) > 15) { fprintf(stderr, "bad write to %s\n", k); abort(); }   // the chip refuses keys over 15 letters
    std::string v((const char *)b, n);
    if (!isKey(k) || flash()[k] != v) writes()++;
    flash()[k] = v;
  }
};
