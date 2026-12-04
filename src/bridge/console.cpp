#include "console.h"

void Console::poll() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (!line_.empty()) {
        Serial.println();
        handler_(line_);
        line_.clear();
      }
    } else if (c == 0x08 || c == 0x7F) {
      if (!line_.empty()) line_.pop_back();
    } else if (line_.size() < 200) {
      line_ += c;
      Serial.write(c);  // echo
    }
  }
}
