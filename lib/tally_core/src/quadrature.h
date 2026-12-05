// Decodes a mechanical rotary encoder (two contacts A/B, Gray code). Call
// update() on every pin change (or poll often); invalid jumps from contact
// bounce are ignored. Returns +1/-1 once per detent.
#pragma once

#include <cstdint>

namespace tally {

class QuadratureDecoder {
 public:
  // Encoders with one full Gray cycle per detent use 4, those with half a
  // cycle per detent (e.g. 24 detents / 12 pulses) use 2.
  explicit QuadratureDecoder(std::uint8_t transitionsPerDetent = 4)
      : perDetent_(transitionsPerDetent) {}

  int update(bool a, bool b) {
    // Index: previous AB, new AB. +1 clockwise, -1 counter-clockwise.
    static constexpr std::int8_t kTable[16] = {0, -1, 1, 0, 1, 0, 0, -1,
                                               -1, 0, 0, 1, 0, 1, -1, 0};
    const std::uint8_t now = static_cast<std::uint8_t>((a ? 2 : 0) | (b ? 1 : 0));
    const std::int8_t step = kTable[(state_ << 2) | now];
    state_ = now;
    count_ = static_cast<std::int8_t>(count_ + step);
    if (count_ >= perDetent_) {
      count_ = 0;
      return 1;
    }
    if (count_ <= -perDetent_) {
      count_ = 0;
      return -1;
    }
    return 0;
  }

  void reset(bool a, bool b) {
    state_ = static_cast<std::uint8_t>((a ? 2 : 0) | (b ? 1 : 0));
    count_ = 0;
  }

 private:
  std::int8_t perDetent_;
  std::uint8_t state_ = 3;  // both contacts open (pull-ups) at rest
  std::int8_t count_ = 0;
};

}  // namespace tally
