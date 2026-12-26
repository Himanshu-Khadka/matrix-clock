// Weather from Open-Meteo (open-meteo.com): the request, the reply and the words for each code. No hardware here.
#pragma once
#include <stdint.h>
#include <time.h>
#include <string>

enum Sky : uint8_t { SKY_CLEAR, SKY_PARTLY, SKY_CLOUDY, SKY_FOG, SKY_RAIN, SKY_SNOW, SKY_STORM };

struct Weather {
  bool   ok = false;
  float  tempC = 0, feelsC = 0, highC = 0, lowC = 0;
  int    code = 0;
  bool   day = true;
  time_t readAt = 0;      // when it was fetched
};

std::string weatherUrl(float lat, float lon);
bool        weatherParse(const char *json, Weather &out);   // leaves out untouched when the reply is no good
Sky         weatherSky(int code);
const char *weatherWords(int code);
int         shownDegrees(float c, bool fahrenheit);

std::string placesUrl(const char *search);
std::string placesParse(const char *json);                  // the page's own short list of places
