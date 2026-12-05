// JSON documents served by the bridge's web interface. Built here so the
// format is unit tested and the web page can be previewed on a PC.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bridge_config.h"
#include "radio_protocol.h"
#include "receiver_registry.h"
#include "station_group.h"

namespace tally {

struct BridgeStatus {
  std::string firmware;
  std::string ethernet;  // "192.168.10.20" or a reason
  std::string sourceStatus;
  bool sourceConnected = false;
  bool radioOk = false;
  std::uint32_t uptimeMs = 0;
  std::uint32_t pairingSeconds = 0;  // > 0 while the pairing window is open
  const TallyFrame* frame = nullptr;
  const ReceiverRegistry* receivers = nullptr;
  std::uint8_t bank = 1;      // bank in use (config.bank may be 0 = auto)
  bool bankConflict = false;
  // Other stations on the same mixer (station_group.h), for the shared view.
  const std::vector<PeerStation>* group = nullptr;
  // PC hub (receivers over Wi-Fi/UDP) instead of a station (ESP-NOW).
  bool hub = false;
};

// {"firmware":..., "ethernet":..., "source":{...}, "radio":{...},
//  "bank":{"bank":2,"auto":true,"first":17,"conflict":false},
//  "group":[{"ip","name","bank","channel"}, ...],
//  "tally":["program","off",...16], "receivers":[{...}]}
std::string statusJson(const BridgeStatus& status, const BridgeConfig& config);

// {"source":{"type","host","port","hasPassword"}, "network", "channel", "bank" (0 = auto),
//  "slots":[{"slot":1,"kind":"input","input":1,"bus":"main","index":1}, ...]}
// The password itself is never sent back.
std::string configJson(const BridgeConfig& config);

std::string macToString(const MacAddress& mac);

}  // namespace tally
