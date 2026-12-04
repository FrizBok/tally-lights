#include "websocket_client.h"

#include "../util/base64.h"

namespace tally {

WebSocketClient::WebSocketClient(RandomSource random) : random_(std::move(random)) {}

std::string WebSocketClient::handshakeRequest(const std::string& host, std::uint16_t port,
                                              const std::string& path) {
  state_ = State::Handshake;
  rx_.clear();
  message_.clear();
  error_.clear();
  std::uint8_t key[16];
  for (int i = 0; i < 16; i += 4) {
    const std::uint32_t r = random_();
    for (int j = 0; j < 4; ++j) key[i + j] = static_cast<std::uint8_t>(r >> (8 * j));
  }
  std::string req = "GET " + path + " HTTP/1.1\r\n";
  req += "Host: " + host + ":" + std::to_string(port) + "\r\n";
  req += "Upgrade: websocket\r\nConnection: Upgrade\r\n";
  req += "Sec-WebSocket-Key: " + base64Encode(key, sizeof key) + "\r\n";
  req += "Sec-WebSocket-Protocol: obswebsocket.json\r\n";
  req += "Sec-WebSocket-Version: 13\r\n\r\n";
  return req;
}

void WebSocketClient::setFailed(const std::string& why) {
  state_ = State::Failed;
  error_ = why;
  rx_.clear();
}

void WebSocketClient::onData(const std::uint8_t* data, std::size_t len,
                             const MessageHandler& onMessage, std::string& outgoing) {
  if (state_ != State::Handshake && state_ != State::Open) return;
  rx_.append(reinterpret_cast<const char*>(data), len);

  if (state_ == State::Handshake) {
    const std::size_t end = rx_.find("\r\n\r\n");
    if (end == std::string::npos) {
      if (rx_.size() > 8192) setFailed("handshake response too long");
      return;
    }
    // "HTTP/1.1 101 Switching Protocols"
    const std::size_t sp = rx_.find(' ');
    if (sp == std::string::npos || rx_.compare(sp + 1, 3, "101") != 0) {
      setFailed("handshake rejected: " + rx_.substr(0, rx_.find("\r\n")));
      return;
    }
    rx_.erase(0, end + 4);
    state_ = State::Open;
  }
  parseFrames(onMessage, outgoing);
}

void WebSocketClient::parseFrames(const MessageHandler& onMessage, std::string& outgoing) {
  while (state_ == State::Open) {
    if (rx_.size() < 2) return;
    const auto* p = reinterpret_cast<const std::uint8_t*>(rx_.data());
    const bool fin = p[0] & 0x80;
    const std::uint8_t opcode = p[0] & 0x0F;
    const bool masked = p[1] & 0x80;
    std::uint64_t payloadLen = p[1] & 0x7F;
    std::size_t header = 2;
    if (payloadLen == 126) {
      if (rx_.size() < 4) return;
      payloadLen = (std::uint64_t(p[2]) << 8) | p[3];
      header = 4;
    } else if (payloadLen == 127) {
      if (rx_.size() < 10) return;
      payloadLen = 0;
      for (int i = 0; i < 8; ++i) payloadLen = (payloadLen << 8) | p[2 + i];
      header = 10;
    }
    if (masked) {
      setFailed("server sent a masked frame");
      return;
    }
    if (payloadLen > kMaxMessage) {
      setFailed("message too large");
      return;
    }
    if (rx_.size() < header + payloadLen) return;
    std::string payload = rx_.substr(header, static_cast<std::size_t>(payloadLen));
    rx_.erase(0, header + static_cast<std::size_t>(payloadLen));

    switch (opcode) {
      case 0x0:  // continuation
      case 0x1:  // text
      case 0x2:  // binary (not used by the JSON protocol, treated as text)
        message_ += payload;
        if (message_.size() > kMaxMessage) {
          setFailed("message too large");
          return;
        }
        if (fin) {
          std::string complete;
          complete.swap(message_);
          onMessage(complete);
        }
        break;
      case 0x8:  // close
        outgoing += closeFrame();
        state_ = State::Closed;
        return;
      case 0x9:  // ping
        outgoing += frame(0xA, payload);
        break;
      case 0xA:  // pong
        break;
      default:
        setFailed("unknown opcode");
        return;
    }
  }
}

std::string WebSocketClient::frame(std::uint8_t opcode, const std::string& payload) {
  std::string out;
  out += static_cast<char>(0x80 | opcode);
  const std::size_t n = payload.size();
  if (n < 126) {
    out += static_cast<char>(0x80 | n);
  } else if (n <= 0xFFFF) {
    out += static_cast<char>(0x80 | 126);
    out += static_cast<char>(n >> 8);
    out += static_cast<char>(n & 0xFF);
  } else {
    out += static_cast<char>(0x80 | 127);
    for (int i = 7; i >= 0; --i) out += static_cast<char>((std::uint64_t(n) >> (8 * i)) & 0xFF);
  }
  const std::uint32_t r = random_();
  const std::uint8_t mask[4] = {static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(r >> 8),
                                static_cast<std::uint8_t>(r >> 16),
                                static_cast<std::uint8_t>(r >> 24)};
  out.append(reinterpret_cast<const char*>(mask), 4);
  for (std::size_t i = 0; i < n; ++i) {
    out += static_cast<char>(static_cast<std::uint8_t>(payload[i]) ^ mask[i % 4]);
  }
  return out;
}

std::string WebSocketClient::textFrame(const std::string& payload) { return frame(0x1, payload); }

std::string WebSocketClient::closeFrame() { return frame(0x8, std::string("\x03\xE8", 2)); }

}  // namespace tally
