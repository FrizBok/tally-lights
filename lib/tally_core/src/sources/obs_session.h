// obs-websocket v5 (OBS Studio 28+, port 4455). Program and preview come
// from the current scenes; preview only exists in studio mode.
#pragma once

#include <string>

#include "source_session.h"
#include "websocket_client.h"

namespace tally {

class ObsSession : public SourceSession {
 public:
  // Subscribed event categories: Scenes (1 << 2) and Ui (1 << 10).
  static constexpr int kEventSubscriptions = (1 << 2) | (1 << 10);

  explicit ObsSession(WebSocketClient::RandomSource random) : ws_(std::move(random)) {}

  void setPassword(const std::string& password) { password_ = password; }

  // Call after the TCP connection is up. Returns the bytes to send.
  std::string onConnected(const std::string& host, std::uint16_t port);
  void onDisconnected();
  // Feed received bytes. Returns bytes to send (may be empty).
  std::string onData(const std::uint8_t* data, std::size_t len);
  std::string onData(const std::string& s) {
    return onData(reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
  }

  // True when the server closed the socket or the protocol failed and the
  // caller should drop the TCP connection.
  bool shouldClose() const { return ws_.failed() || ws_.closed() || authFailed_; }
  bool studioMode() const { return studioMode_; }

  // base64(sha256(base64(sha256(password + salt)) + challenge))
  static std::string authString(const std::string& password, const std::string& salt,
                                const std::string& challenge);

 private:
  void handleMessage(const std::string& json, std::string& out);
  std::string request(const char* type, const char* id);
  void setScene(std::string& slot, const std::string& name);

  WebSocketClient ws_;
  std::string password_;
  bool studioMode_ = false;
  bool haveProgram_ = false;
  bool authFailed_ = false;
};

}  // namespace tally
