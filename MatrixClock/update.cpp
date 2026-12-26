#include "update.h"
#include "config.h"
#include "json.h"
#include "version.h"
#include <ctype.h>
#include <string.h>

static const char *const RELEASES = "https://github.com/" FW_REPO "/releases/";

std::string releaseUrl() { return std::string(RELEASES) + "latest/download/version.json"; }
std::string firmwareUrl(const Release &r) { return std::string(RELEASES) + "download/" + r.tag + "/MatrixClock.bin"; }
std::string versionText(uint32_t build) { return std::string(FW_VERSION) + "." + std::to_string(build); }

bool releaseParse(const char *json, Release &out) {
  Release r;
  double build, size;
  if (!jsonNumber(jsonFind(json, "build"), build) || build < 1 || build > 1e9) return false;
  if (!jsonNumber(jsonFind(json, "size"), size) || size < 100000 || size > MAX_FIRMWARE) return false;
  if (!jsonText(jsonFind(json, "tag"), r.tag, sizeof(r.tag)) || !r.tag[0]) return false;
  if (!jsonText(jsonFind(json, "md5"), r.md5, sizeof(r.md5)) || strlen(r.md5) != 32) return false;
  for (const char *p = r.tag; *p; p++) if (!isalnum((unsigned char)*p) && *p != '.' && *p != '-') return false;
  for (const char *p = r.md5; *p; p++) if (!isxdigit((unsigned char)*p)) return false;
  r.build = (uint32_t)build;
  r.size = (uint32_t)size;
  out = r;
  return true;
}
