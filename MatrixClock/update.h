// New versions: what GitHub says is the latest, and when it is a good moment to install it. No hardware here.
#pragma once
#include <stdint.h>
#include <time.h>
#include <string>

enum UpdatePhase : uint8_t { UPDATE_IDLE, UPDATE_CHECKING, UPDATE_LOADING, UPDATE_READY, UPDATE_FAILED };

struct Release {
  uint32_t build = 0;
  uint32_t size = 0;
  char     tag[24] = "";      // like v1.1.12
  char     sha256[65] = "";   // the fingerprint of MatrixClock.bin
};

struct Updates {
  UpdatePhase phase = UPDATE_IDLE;
  int         percent = 0;
  Release     latest;
  time_t      checkedAt = 0;
  uint32_t    badBuild = 0;   // a version that was undone; it isn't installed by itself again
  bool        onTrial = false;
  bool        fromFile = false;   // a file is arriving from the page
  std::string problem;
};

std::string releaseUrl();                                  // GitHub's description of the latest version
std::string firmwareUrl(const Release &r);
bool        releaseParse(const char *json, Release &out);  // leaves out untouched when anything looks wrong
std::string versionText(uint32_t build);
