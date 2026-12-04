// vMix TCP API (port 8099). After connecting the client sends
// "SUBSCRIBE TALLY" and vMix pushes "TALLY OK <digits>" on every change, one
// digit per input: 0 off, 1 program, 2 preview.
#pragma once

#include <string>

#include "source_session.h"

namespace tally {

class VmixSession : public SourceSession {
 public:
  // Call after the TCP connection is up. Returns the bytes to send.
  std::string onConnected();
  // Call when the TCP connection dropped.
  void onDisconnected();
  // Feed received bytes (any chunking).
  void onData(const char* data, std::size_t len);
  void onData(const std::string& s) { onData(s.data(), s.size()); }

  // vMix version reported by the server, empty until known.
  const std::string& version() const { return version_; }

 private:
  void handleLine(const std::string& line);

  std::string buffer_;
  std::string version_;
};

}  // namespace tally
