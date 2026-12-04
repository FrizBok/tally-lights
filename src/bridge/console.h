// Serial console of the bridge (115200 baud). Accepts every configuration
// command (see bridge_config.h) plus: show, status, save, reset, help.
#pragma once

#include <Arduino.h>

#include <functional>
#include <string>

class Console {
 public:
  using Handler = std::function<void(const std::string& line)>;

  explicit Console(Handler handler) : handler_(std::move(handler)) {}
  void poll();

 private:
  Handler handler_;
  std::string line_;
};
