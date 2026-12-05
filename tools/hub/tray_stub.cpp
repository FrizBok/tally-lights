// Linux/macOS: no tray; the hub runs in a terminal.
#include "tray.h"

#include <cstdio>

namespace tray {

bool begin(std::function<void(Action)>) { return false; }
void setStatus(const std::string&, bool, bool) {}
void pump() {}
void end() {}
void openUrl(const std::string& url) { std::printf("open %s in a browser\n", url.c_str()); }

}  // namespace tray
