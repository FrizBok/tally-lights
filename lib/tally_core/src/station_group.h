// Several stations on the same mixer form a group: each one drives up to
// kMaxReceivers cameras in its own bank (1 = cameras 1-16, 2 = 17-32, ...),
// they share one web view and use different radio channels. Stations find
// each other over mDNS; stations on another mixer are a separate control
// room and stay apart.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bridge_config.h"

namespace tally {

// Another station as advertised over mDNS (service _tally._tcp).
struct PeerStation {
  std::uint32_t ip = 0;  // IPv4, first octet in the top byte
  std::string name;
  std::uint8_t bank = 0;      // bank it uses now (1..kMaxBanks), 0 = unknown
  bool bankAuto = true;       // bank chosen automatically
  std::uint8_t channel = 0;   // radio channel
  SourceType sourceType = SourceType::None;
  std::string sourceHost;
};

// "192.168.10.5" <-> 0xC0A80A05. parseIp returns false for anything else.
bool parseIp(const std::string& text, std::uint32_t& ip);
std::string ipToString(std::uint32_t ip);

// True if both point at the same mixer: same source type (not none) and the
// same host (letter case ignored).
bool sameMixer(const SourceConfig& own, SourceType type, const std::string& host);

// The peers that belong to this station's group (same mixer, other IP).
std::vector<PeerStation> groupPeers(const SourceConfig& own, std::uint32_t ownIp,
                                    const std::vector<PeerStation>& peers);

// Bank this station uses. A fixed bank (1..kMaxBanks) is kept. With
// `configured` 0 (auto) the station keeps `current` (its last bank) as long
// as no peer of the group uses it, so camera numbers do not change during a
// show when a station goes away. On a clash it gives way to a fixed peer and
// to an automatic peer with a lower IP address and takes the lowest bank no
// peer uses. `current` 0 = none yet (first start).
std::uint8_t chooseBank(std::uint8_t configured, std::uint8_t current, std::uint32_t ownIp,
                        const std::vector<PeerStation>& group);

// True if a peer of the group uses the same bank.
bool bankConflict(std::uint8_t bank, const std::vector<PeerStation>& group);

// Radio channel for this station. If a peer with a lower bank (or the same
// bank and a lower IP) already uses `current`, the station moves to the one
// of channels 1/6/11 that no peer uses (else the one used least). Otherwise
// it keeps `current`.
std::uint8_t groupChannel(std::uint8_t current, std::uint8_t bank, std::uint32_t ownIp,
                          const std::vector<PeerStation>& group);

}  // namespace tally
