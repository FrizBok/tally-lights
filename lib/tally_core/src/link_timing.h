// Timing helpers: when the bridge transmits, and when a receiver considers
// the radio link lost. All times are milliseconds from a monotonic clock
// (millis() on the ESP32); wrap-around of uint32_t is handled.
#pragma once

#include <cstdint>

namespace tally {

struct TxTiming {
  // Full state is repeated at this interval even without changes.
  std::uint32_t keepaliveIntervalMs = 100;
  // On change the frame is sent this many times in total ...
  std::uint8_t burstCount = 3;
  // ... spaced this far apart.
  std::uint32_t burstSpacingMs = 5;
};

// Decides when the bridge sends a tally frame.
class TxScheduler {
 public:
  explicit TxScheduler(TxTiming timing = {}) : timing_(timing) {}

  // Call when the computed tally changed. The next poll() sends immediately.
  void notifyChanged() { burstRemaining_ = timing_.burstCount; pendingNow_ = true; }

  // Returns true if a frame should be transmitted now. Call often (every
  // loop iteration); a true result means "send once".
  bool poll(std::uint32_t nowMs);

 private:
  static bool reached(std::uint32_t now, std::uint32_t deadline) {
    return static_cast<std::int32_t>(now - deadline) >= 0;
  }

  TxTiming timing_;
  bool started_ = false;
  bool pendingNow_ = false;
  std::uint8_t burstRemaining_ = 0;
  std::uint32_t nextBurstMs_ = 0;
  std::uint32_t nextKeepaliveMs_ = 0;
};

// Receiver side: tracks valid frames and reports whether the link is alive.
class LinkMonitor {
 public:
  explicit LinkMonitor(std::uint32_t timeoutMs = 2000) : timeoutMs_(timeoutMs) {}

  void onFrame(std::uint32_t nowMs, std::uint16_t sequence);

  bool linkAlive(std::uint32_t nowMs) const {
    return seen_ && (nowMs - lastFrameMs_) < timeoutMs_;
  }

  // Frames that never arrived according to the sequence numbers. Repeated
  // frames of a burst carry their own sequence number, so this counts real
  // over-the-air losses.
  std::uint32_t lostFrames() const { return lost_; }
  std::uint32_t receivedFrames() const { return received_; }

 private:
  std::uint32_t timeoutMs_;
  bool seen_ = false;
  std::uint32_t lastFrameMs_ = 0;
  std::uint16_t lastSequence_ = 0;
  std::uint32_t lost_ = 0;
  std::uint32_t received_ = 0;
};

}  // namespace tally
