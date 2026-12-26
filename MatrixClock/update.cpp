#include "update.h"
#include "config.h"
#include "json.h"
#include "version.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// The answer to this comes straight from GitHub's own server, with nothing to follow elsewhere. It names the
// fingerprint of the firmware file, so the file itself may then come from any server.
std::string releaseUrl() { return "https://api.github.com/repos/" FW_REPO "/releases/latest"; }
std::string firmwareUrl(const Release &r) { return std::string("https://github.com/" FW_REPO "/releases/download/") + r.tag + "/MatrixClock.bin"; }
std::string versionText(uint32_t build) { return std::string(FW_VERSION) + "." + std::to_string(build); }

bool releaseParse(const char *json, Release &out) {
  Release r;
  if (!jsonText(jsonFind(json, "tag_name"), r.tag, sizeof(r.tag)) || !r.tag[0]) return false;
  for (const char *p = r.tag; *p; p++) if (!isalnum((unsigned char)*p) && *p != '.' && *p != '-') return false;
  const char *dot = strrchr(r.tag, '.');                     // v1.3.12: the build is what follows the last dot
  if (!dot || !dot[1] || strlen(dot + 1) > 9 || strspn(dot + 1, "0123456789") != strlen(dot + 1)) return false;
  r.build = (uint32_t)atol(dot + 1);
  if (!r.build) return false;

  for (const char *file = jsonNext(jsonFind(json, "assets")); file; file = jsonNext(file)) {
    char name[24], digest[80];
    double size;
    if (!jsonText(jsonFind(file, "name"), name, sizeof(name)) || strcmp(name, "MatrixClock.bin")) continue;
    if (!jsonNumber(jsonFind(file, "size"), size) || size < 100000 || size > MAX_FIRMWARE) return false;
    if (!jsonText(jsonFind(file, "digest"), digest, sizeof(digest)) || strncmp(digest, "sha256:", 7) || strlen(digest) != 71) return false;
    if (strspn(digest + 7, "0123456789abcdefABCDEF") != 64) return false;
    memcpy(r.sha256, digest + 7, 65);
    r.size = (uint32_t)size;
    out = r;
    return true;
  }
  return false;
}
