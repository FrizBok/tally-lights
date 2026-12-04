// Receiver side: finds the bridge's radio channel by itself. While tally
// frames arrive it stays put; after `kSearchAfterMs` without frames it hops
// through channels 1..13, listening `kDwellMs` on each. The bridge sends
// every 100 ms, so 250 ms per channel is enough to catch a frame.
#pragma once

#include <cstdint>

namespace tally {

class ChannelScanner {
 public:
  static constexpr std::uint8_t kFirstChannel = 1;
  static constexpr std::uint8_t kLastChannel = 13;
  static constexpr std::uint32_t kSearchAfterMs = 3000;
  static constexpr std::uint32_t kDwellMs = 250;

  explicit ChannelScanner(std::uint8_t startChannel) : channel_(clamp(startChannel)) {}

  std::uint8_t channel() const { return channel_; }
  bool searching() const { return searching_; }

  // Call every loop. Returns true when the radio must switch to channel().
  bool poll(std::uint32_t nowMs, std::uint32_t lastFrameMs, bool everReceived);

 private:
  static std::uint8_t clamp(std::uint8_t c) {
    return c < kFirstChannel || c > kLastChannel ? kFirstChannel : c;
  }

  std::uint8_t channel_;
  bool searching_ = false;
  bool started_ = false;
  std::uint32_t startMs_ = 0;
  std::uint32_t hopMs_ = 0;
};

}  // namespace tally
