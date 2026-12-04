#include "vmix_session.h"

namespace tally {
namespace {
// Protects against a peer that never sends a newline.
constexpr std::size_t kMaxLine = 4096;
}  // namespace

std::string VmixSession::onConnected() {
  buffer_.clear();
  // TALLY asks for the current state once, SUBSCRIBE for every change.
  return "SUBSCRIBE TALLY\r\nTALLY\r\n";
}

void VmixSession::onDisconnected() {
  buffer_.clear();
  setConnected(false);
}

void VmixSession::onData(const char* data, std::size_t len) {
  for (std::size_t i = 0; i < len; ++i) {
    const char c = data[i];
    if (c == '\n') {
      if (!buffer_.empty() && buffer_.back() == '\r') buffer_.pop_back();
      handleLine(buffer_);
      buffer_.clear();
    } else if (buffer_.size() < kMaxLine) {
      buffer_ += c;
    }
  }
}

void VmixSession::handleLine(const std::string& line) {
  static const std::string kTally = "TALLY OK ";
  static const std::string kVersion = "VERSION OK ";
  if (line.compare(0, kVersion.size(), kVersion) == 0) {
    version_ = line.substr(kVersion.size());
    return;
  }
  if (line.compare(0, kTally.size(), kTally) != 0) return;

  const std::string digits = line.substr(kTally.size());
  std::vector<TallyState> tally(digits.size() + 1, TallyState::Off);
  for (std::size_t i = 0; i < digits.size(); ++i) {
    switch (digits[i]) {
      case '1': tally[i + 1] = TallyState::Program; break;
      case '2': tally[i + 1] = TallyState::Preview; break;
      default: break;  // '0' or anything unexpected: off
    }
  }
  if (tally != snapshot_.inputTally || !snapshot_.connected) {
    snapshot_.inputTally = std::move(tally);
    markChanged();
  }
  setConnected(true);
}

}  // namespace tally
