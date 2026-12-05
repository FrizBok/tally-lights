#include "receiver_registry.h"

#include <algorithm>

namespace tally {

bool ReceiverRegistry::onStatus(const MacAddress& mac, const StatusFrame& s, std::int8_t rssi,
                                std::uint32_t nowMs) {
  auto it = std::find_if(receivers_.begin(), receivers_.end(),
                         [&](const ReceiverInfo& r) { return r.mac == mac; });
  if (it == receivers_.end()) {
    if (receivers_.size() >= kCapacity) return false;
    receivers_.push_back(ReceiverInfo{});
    it = receivers_.end() - 1;
    it->mac = mac;
  }
  it->id = s.receiverId;
  it->batteryMillivolts = s.batteryMillivolts;
  it->batteryPercent = s.batteryPercent;
  it->rssiAtReceiver = s.rssi;
  it->rssiAtBridge = rssi;
  it->flags = s.flags;
  it->firmwareVersion = s.firmwareVersion;
  it->brightness = s.brightness;
  it->lastSeenMs = nowMs;
  ++it->statusCount;
  if (s.hasEcho) {
    const std::uint16_t sinceStamp = static_cast<std::uint16_t>(nowMs - s.echoStamp);
    // An echo older than the last report is stale (sender restarted).
    it->latencyMs = sinceStamp >= s.echoAgeMs && sinceStamp - s.echoAgeMs < 5000
                        ? static_cast<std::uint16_t>(sinceStamp - s.echoAgeMs)
                        : ReceiverInfo::kUnknownLatency;
  }
  return true;
}

std::vector<const ReceiverInfo*> ReceiverRegistry::withId(ReceiverId id, std::uint32_t nowMs) const {
  std::vector<const ReceiverInfo*> out;
  for (const auto& r : receivers_) {
    if (r.id == id && r.online(nowMs)) out.push_back(&r);
  }
  std::sort(out.begin(), out.end(),
            [](const ReceiverInfo* a, const ReceiverInfo* b) { return a->lastSeenMs > b->lastSeenMs; });
  return out;
}

const ReceiverInfo* ReceiverRegistry::find(const MacAddress& mac) const {
  for (const auto& r : receivers_) {
    if (r.mac == mac) return &r;
  }
  return nullptr;
}

void ReceiverRegistry::prune(std::uint32_t nowMs, std::uint32_t maxAgeMs) {
  receivers_.erase(std::remove_if(receivers_.begin(), receivers_.end(),
                                  [&](const ReceiverInfo& r) { return nowMs - r.lastSeenMs > maxAgeMs; }),
                   receivers_.end());
}

void ReceiverRegistry::remove(const MacAddress& mac) {
  receivers_.erase(std::remove_if(receivers_.begin(), receivers_.end(),
                                  [&](const ReceiverInfo& r) { return r.mac == mac; }),
                   receivers_.end());
}

}  // namespace tally
