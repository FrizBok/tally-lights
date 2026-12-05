// Minimal SHA-256 for the OBS WebSocket authentication and the radio frame
// signature. Portable so the
// same code runs in unit tests and on the ESP32.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace tally {

using Sha256Digest = std::array<std::uint8_t, 32>;

class Sha256 {
 public:
  Sha256();
  void update(const std::uint8_t* data, std::size_t len);
  void update(const std::string& s) {
    update(reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
  }
  Sha256Digest finish();

  static Sha256Digest hash(const std::string& s) {
    Sha256 h;
    h.update(s);
    return h.finish();
  }

 private:
  void block(const std::uint8_t* p);
  std::array<std::uint32_t, 8> state_;
  std::array<std::uint8_t, 64> buffer_{};
  std::size_t bufferLen_ = 0;
  std::uint64_t totalLen_ = 0;
};

// HMAC-SHA256 (RFC 2104). Used to sign radio frames with the station key.
Sha256Digest hmacSha256(const std::uint8_t* key, std::size_t keyLen, const std::uint8_t* data,
                        std::size_t len);

}  // namespace tally
