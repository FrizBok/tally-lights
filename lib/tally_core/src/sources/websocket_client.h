// Minimal WebSocket client protocol (RFC 6455) without any I/O: builds the
// HTTP upgrade request, checks the response, masks outgoing frames and
// reassembles incoming text messages. Enough for obs-websocket.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace tally {

class WebSocketClient {
 public:
  using MessageHandler = std::function<void(const std::string&)>;
  // Supplies random bytes for the handshake key and frame masks.
  using RandomSource = std::function<std::uint32_t()>;

  explicit WebSocketClient(RandomSource random);

  // Bytes of the HTTP upgrade request. Resets the client state.
  std::string handshakeRequest(const std::string& host, std::uint16_t port,
                               const std::string& path = "/");

  // Feed received bytes. Complete text messages go to `onMessage`; control
  // frames that need an answer (ping) queue bytes in `outgoing`.
  void onData(const std::uint8_t* data, std::size_t len, const MessageHandler& onMessage,
              std::string& outgoing);

  // A masked text frame carrying `payload`.
  std::string textFrame(const std::string& payload);
  std::string closeFrame();

  bool open() const { return state_ == State::Open; }
  bool failed() const { return state_ == State::Failed; }
  bool closed() const { return state_ == State::Closed; }
  const std::string& error() const { return error_; }

  // Largest message accepted; obs-websocket messages we use are small.
  static constexpr std::size_t kMaxMessage = 16 * 1024;

 private:
  enum class State : std::uint8_t { Idle, Handshake, Open, Closed, Failed };

  std::string frame(std::uint8_t opcode, const std::string& payload);
  void parseFrames(const MessageHandler& onMessage, std::string& outgoing);
  void setFailed(const std::string& why);

  RandomSource random_;
  State state_ = State::Idle;
  std::string rx_;
  std::string message_;  // fragments of the current message
  std::string error_;
};

}  // namespace tally
