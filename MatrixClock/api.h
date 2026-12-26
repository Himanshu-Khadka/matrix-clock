// What the web page can ask the clock. Used by web.cpp on the clock and by the tests on a PC.
#pragma once
#include <functional>
#include <string>
#include "app.h"

struct Reply { int status; std::string body; };
typedef std::function<bool(const char *name, std::string &value)> Args;   // false when the page didn't send it

// post is true for changes. fromPage must be true for those: it proves the clock's own page sent them.
Reply apiHandle(App &app, bool post, const std::string &path, const Args &args, bool fromPage);
