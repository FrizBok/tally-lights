#include "channel_scanner.h"

namespace tally {

bool ChannelScanner::poll(std::uint32_t nowMs, std::uint32_t lastFrameMs, bool everReceived) {
  if (!started_) {
    started_ = true;
    startMs_ = nowMs;
  }
  const std::uint32_t reference = everReceived ? lastFrameMs : startMs_;
  const bool quiet = nowMs - reference >= kSearchAfterMs;
  // A frame arrived while hopping: stay on this channel.
  if (searching_ && everReceived && nowMs - lastFrameMs < kDwellMs) {
    searching_ = false;
    return false;
  }
  if (!quiet) return false;
  if (!searching_) {
    searching_ = true;
    hopMs_ = nowMs;
    return false;  // first listen once more on the last good channel
  }
  if (nowMs - hopMs_ < kDwellMs) return false;
  hopMs_ = nowMs;
  channel_ = channel_ >= kLastChannel ? kFirstChannel : static_cast<std::uint8_t>(channel_ + 1);
  return true;
}

}  // namespace tally
