#include "link_timing.h"

namespace tally {

bool TxScheduler::poll(std::uint32_t nowMs) {
  if (!started_) {
    started_ = true;
    nextKeepaliveMs_ = nowMs;  // send right away after boot
  }
  bool send = false;
  if (pendingNow_) {
    pendingNow_ = false;
    send = true;
  } else if (burstRemaining_ > 0 && reached(nowMs, nextBurstMs_)) {
    send = true;
  } else if (burstRemaining_ == 0 && reached(nowMs, nextKeepaliveMs_)) {
    send = true;
  }
  if (!send) return false;

  if (burstRemaining_ > 0) {
    --burstRemaining_;
    nextBurstMs_ = nowMs + timing_.burstSpacingMs;
  }
  nextKeepaliveMs_ = nowMs + timing_.keepaliveIntervalMs;
  return true;
}

void LinkMonitor::onFrame(std::uint32_t nowMs, std::uint16_t sequence) {
  if (seen_) {
    const std::uint16_t delta = static_cast<std::uint16_t>(sequence - lastSequence_);
    if (delta == 0) return;  // exact duplicate
    // Large jumps (bridge reboot, > 1000 missing) are not counted as loss.
    if (delta > 1 && delta < 1000) lost_ += delta - 1u;
  }
  seen_ = true;
  lastSequence_ = sequence;
  lastFrameMs_ = nowMs;
  ++received_;
}

}  // namespace tally
