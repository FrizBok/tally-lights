// Bridge side: keeps track of the receivers heard over the radio, for the
// status display (battery, signal, firmware) and for addressing commands.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "radio_protocol.h"

namespace tally {

using MacAddress = std::array<std::uint8_t, 6>;

struct ReceiverInfo {
  MacAddress mac{};
  ReceiverId id = kUnassignedReceiver;
  std::uint16_t batteryMillivolts = 0;
  std::uint8_t batteryPercent = 255;
  std::int8_t rssiAtReceiver = 0;  // how well the receiver hears the bridge
  std::int8_t rssiAtBridge = 0;    // how well the bridge hears the receiver
  std::uint8_t flags = 0;
  std::uint16_t firmwareVersion = 0;
  std::uint8_t brightness = 0;
  std::uint32_t lastSeenMs = 0;
  std::uint32_t statusCount = 0;
  // Time a tally frame took from this sender to the receiver and back as a
  // status echo, in ms; kUnknownLatency until a stamped frame was echoed.
  std::uint16_t latencyMs = kUnknownLatency;
  static constexpr std::uint16_t kUnknownLatency = 0xFFFF;

  bool online(std::uint32_t nowMs) const { return nowMs - lastSeenMs < kOfflineAfterMs; }
  static constexpr std::uint32_t kOfflineAfterMs = 6000;  // 3 missed reports
};

class ReceiverRegistry {
 public:
  static constexpr std::size_t kCapacity = 64;  // more devices than slots

  // Records a status frame. Returns false if the registry is full. `nowMs`
  // must be the clock whose low 16 bits stamp the tally frames.
  bool onStatus(const MacAddress& mac, const StatusFrame& status, std::int8_t rssi,
                std::uint32_t nowMs);

  const std::vector<ReceiverInfo>& all() const { return receivers_; }
  // Receivers currently reporting `id`, newest first. More than one means
  // two devices were given the same number.
  std::vector<const ReceiverInfo*> withId(ReceiverId id, std::uint32_t nowMs) const;
  const ReceiverInfo* find(const MacAddress& mac) const;

  // Forgets one receiver (after it was unpaired).
  void remove(const MacAddress& mac);

  // Drops receivers not heard for `maxAgeMs`.
  void prune(std::uint32_t nowMs, std::uint32_t maxAgeMs = 10 * 60 * 1000);

 private:
  std::vector<ReceiverInfo> receivers_;
};

}  // namespace tally
