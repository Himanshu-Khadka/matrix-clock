// Just enough JSON: find a value in a reply, and write text safely into one.
#pragma once
#include <string>

const char *jsonFind(const char *object, const char *key);        // value of a key directly inside an object, or null
const char *jsonNext(const char *arrayOrItem);                    // first item of an array, then each next one, or null
bool        jsonNumber(const char *value, double &out);
bool        jsonText(const char *value, char *out, int len);      // whole UTF-8 letters only, always ends with \0
std::string jsonQuote(const char *text);                          // "text" with quotes and escapes
