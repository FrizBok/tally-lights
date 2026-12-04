// Web interface of the bridge on port 80 (Ethernet). Serves the page from
// web/index.html (embedded at build time) and a small JSON API:
//   GET  /api/status   live state, see tally::statusJson
//   GET  /api/config   settings without password, see tally::configJson
//   POST /api/config   body: configuration command lines; applied and saved
//   POST /api/command  body: one receiver command (identify/renumber/brightness)
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace web_ui {

struct Handlers {
  std::function<std::string()> status;
  std::function<std::string()> config;
  // Applies the lines; returns error messages (empty = applied and saved).
  std::function<std::vector<std::string>(const std::string& body)> applyConfig;
  // Returns false if the command is unknown.
  std::function<bool(const std::string& line)> command;
};

void begin(const Handlers& handlers);
void poll();

}  // namespace web_ui
