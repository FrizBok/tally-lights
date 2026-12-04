// Common base of the protocol sessions for ATEM, vMix and OBS.
//
// A session is pure protocol logic: the firmware (or the host test tool)
// owns the socket, feeds received bytes in and sends whatever the session
// queues for output. That keeps every protocol testable on the PC.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "../tally_mapping.h"

namespace tally {

enum class SourceType : std::uint8_t { None = 0, Atem = 1, Vmix = 2, Obs = 3 };

const char* toString(SourceType t);
bool parseSourceType(const std::string& s, SourceType& out);
std::uint16_t defaultPort(SourceType t);

class SourceSession {
 public:
  virtual ~SourceSession() = default;

  // Current switcher state. snapshot().connected is false until the
  // protocol handshake finished and the initial state is known.
  const SourceSnapshot& snapshot() const { return snapshot_; }

  // True once after every change of the snapshot.
  bool takeChanged() {
    const bool c = changed_;
    changed_ = false;
    return c;
  }

  // Human readable reason of the last protocol failure, for the status page.
  const std::string& lastError() const { return lastError_; }

 protected:
  void markChanged() { changed_ = true; }
  void setConnected(bool c) {
    if (snapshot_.connected != c) {
      snapshot_.connected = c;
      changed_ = true;
    }
  }
  void fail(const std::string& why) {
    lastError_ = why;
    setConnected(false);
  }

  SourceSnapshot snapshot_;
  std::string lastError_;

 private:
  bool changed_ = false;
};

}  // namespace tally
